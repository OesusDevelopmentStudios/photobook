/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "WebMediaFetcher.hpp"

#include <functional>
#include <optional>

#include <KLocalizedString>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QMimeDatabase>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QPromise>
#include <QRegularExpression>

#include "MediaLoader.hpp"
#include "hlp/MediaFiles.hpp"

namespace photobook::local_media
{

namespace
{

// One fetch, shared by its reply's handlers
struct Fetch
{
    QPromise<WebFetchResult> promise;
    QFile file;  // the part file, open once the answer has been checked
    QString name;
    qint64 received = 0;
    bool checked = false;
    std::optional<WebFetchFailure> failure;  // found while it ran; the reply is aborted for it
    std::optional<std::stop_callback<std::function<void()>>> onStop;
};

QMimeType answerType(const QNetworkReply* reply)
{
    const QString type = reply->header(QNetworkRequest::ContentTypeHeader).toString().section(QLatin1Char(';'), 0, 0);
    return QMimeDatabase().mimeTypeForName(type.trimmed().toLower());
}

bool isShownType(const QMimeType& type)
{
    return type.isValid() && (readableImageMimeTypes().contains(type.name()) || isVideoType(type));
}

// Content-Disposition's filename, else the address's last part; with the type's suffix if it lacks one
QString fileNameFor(const QNetworkReply* reply, const QMimeType& type)
{
    static const QRegularExpression dispositionName(QStringLiteral("filename\\s*=\\s*\"?([^\";]+)\"?"));
    const QString disposition = QString::fromUtf8(reply->rawHeader("Content-Disposition"));
    const QRegularExpressionMatch match = dispositionName.match(disposition);
    QString name = QFileInfo(match.hasMatch() ? match.captured(1).trimmed() : reply->url().fileName()).fileName();
    if (name.isEmpty() || name.startsWith(QLatin1Char('.')))
    {
        name = QStringLiteral("dropped") + name;
    }

    if (!type.suffixes().contains(QFileInfo(name).suffix().toLower()) && !type.preferredSuffix().isEmpty())
    {
        name += QLatin1Char('.') + type.preferredSuffix();
    }

    return name;
}

// " (2)", " (3)"… before the suffix when the name is taken, also by a fetch still on its way
QString freePath(const QDir& folder, const QString& name)
{
    const QFileInfo info(name);
    const QString suffix = info.suffix().isEmpty() ? QString() : QLatin1Char('.') + info.suffix();
    QString candidate = name;
    for (int number = 2; QFileInfo::exists(folder.filePath(candidate)) ||
                         QFileInfo::exists(folder.filePath(candidate + QStringLiteral(".part")));
         ++number)
    {
        candidate = QStringLiteral("%1 (%2)%3").arg(info.completeBaseName()).arg(number).arg(suffix);
    }

    return folder.filePath(candidate);
}

}  // namespace

WebMediaFetcher::WebMediaFetcher(QString folder, qint64 maxBytes)
    : m_folder(std::move(folder))
    , m_maxBytes(maxBytes)
    , m_network(std::make_unique<QNetworkAccessManager>())
{
    m_network->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
}

WebMediaFetcher::~WebMediaFetcher() = default;

QFuture<WebFetchResult> WebMediaFetcher::fetch(const QUrl& url, std::stop_token stopToken)
{
    auto fetch = std::make_shared<Fetch>();
    fetch->promise.start();
    QFuture<WebFetchResult> future = fetch->promise.future();
    // An abort from a handler may finish it again.
    const auto finish = [](Fetch& done, const WebFetchResult& result) {
        if (done.promise.future().isFinished())
        {
            return;
        }

        if (done.file.isOpen())
        {
            done.file.close();
        }

        if (!result.has_value() && !done.file.fileName().isEmpty())
        {
            done.file.remove();
        }

        done.promise.addResult(result);
        done.promise.finish();
    };

    if (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https"))
    {
        finish(*fetch, std::unexpected(WebFetchFailure{WebFetchError::NotAWebAddress, {}}));
        return future;
    }

    QNetworkReply* reply = m_network->get(QNetworkRequest(url));
    const QDir folder(m_folder);
    const qint64 maxBytes = m_maxBytes;
    const auto fail = [reply](Fetch& failed, WebFetchFailure failure) {
        failed.failure = std::move(failure);
        reply->abort();  // finished() follows and reports it
    };

    // The final answer's headers, after any redirect; an error answer is left to finished().
    const auto check = [reply, folder, maxBytes, fail](Fetch& checking) {
        checking.checked = true;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300)
        {
            return;
        }

        const QMimeType type = answerType(reply);
        if (!isShownType(type))
        {
            fail(checking, {WebFetchError::NotMedia, type.name()});
            return;
        }

        if (reply->header(QNetworkRequest::ContentLengthHeader).toLongLong() > maxBytes)
        {
            fail(checking, {WebFetchError::TooLarge, QLocale().formattedDataSize(maxBytes)});
            return;
        }

        if (!folder.mkpath(QStringLiteral(".")))
        {
            fail(checking, {WebFetchError::FileError, folder.path()});
            return;
        }

        const QString path = freePath(folder, fileNameFor(reply, type));
        checking.name = QFileInfo(path).fileName();
        checking.file.setFileName(path + QStringLiteral(".part"));
        if (!checking.file.open(QIODevice::WriteOnly))
        {
            fail(checking, {WebFetchError::FileError, checking.file.errorString()});
        }
    };

    QObject::connect(reply, &QNetworkReply::readyRead, reply, [reply, fetch, check, fail, maxBytes]() {
        if (!fetch->checked)
        {
            check(*fetch);
        }

        if (fetch->failure.has_value())
        {
            return;  // aborted
        }

        if (!fetch->file.isOpen())
        {
            reply->readAll();  // an error page, which finished() reports
            return;
        }

        const QByteArray bytes = reply->readAll();
        fetch->received += bytes.size();
        if (fetch->received > maxBytes)
        {
            fail(*fetch, {WebFetchError::TooLarge, QLocale().formattedDataSize(maxBytes)});
        }
        else if (fetch->file.write(bytes) != bytes.size())
        {
            fail(*fetch, {WebFetchError::FileError, fetch->file.errorString()});
        }
    });

    QObject::connect(reply, &QNetworkReply::finished, reply, [reply, fetch, check, finish]() {
        reply->deleteLater();
        if (!fetch->failure.has_value() && reply->error() == QNetworkReply::NoError && !fetch->checked)
        {
            check(*fetch);  // an empty answer brings no readyRead
        }

        if (fetch->failure.has_value())
        {
            finish(*fetch, std::unexpected(*fetch->failure));
        }
        else if (reply->error() == QNetworkReply::OperationCanceledError)
        {
            finish(*fetch, std::unexpected(WebFetchFailure{WebFetchError::Stopped, {}}));
        }
        else if (reply->error() != QNetworkReply::NoError)
        {
            finish(*fetch, std::unexpected(WebFetchFailure{WebFetchError::Network, reply->errorString()}));
        }
        else if (!fetch->file.isOpen())
        {
            finish(*fetch, std::unexpected(WebFetchFailure{WebFetchError::FileError, {}}));
        }
        else
        {
            fetch->file.close();
            // Its own part file holds the name until now; another file may have taken it meanwhile.
            const QDir folder = QFileInfo(fetch->file).dir();
            const QString wanted = folder.filePath(fetch->name);
            const QString path = QFileInfo::exists(wanted) ? freePath(folder, fetch->name) : wanted;
            if (fetch->file.rename(path))
            {
                finish(*fetch, path);
            }
            else
            {
                finish(*fetch, std::unexpected(WebFetchFailure{WebFetchError::FileError, fetch->file.errorString()}));
            }
        }
    });

    // Queued: a stop may come from inside a handler of this reply.
    fetch->onStop.emplace(stopToken, [reply = QPointer(reply)]() {
        if (reply)
        {
            QMetaObject::invokeMethod(reply, &QNetworkReply::abort, Qt::QueuedConnection);
        }
    });
    return future;
}

void WebMediaFetcher::emptyFolder() const
{
    QDir(m_folder).removeRecursively();
}

QString describe(const WebFetchFailure& failure)
{
    switch (failure.error)
    {
    case WebFetchError::NotAWebAddress:
        return i18nc("@info", "The dropped item is not a web address.");
    case WebFetchError::NotMedia:
        return i18nc("@info", "The dropped address is not a photo or video.");
    case WebFetchError::TooLarge:
        return i18nc(
            "@info %1 is a size, e.g. 200 MB", "The dropped photo or video is larger than %1.", failure.detail);
    case WebFetchError::Network:
        return i18nc("@info %1 is the reason", "The dropped address could not be loaded: %1", failure.detail);
    case WebFetchError::FileError:
        return i18nc("@info %1 is the reason", "The dropped photo or video could not be saved: %1", failure.detail);
    case WebFetchError::Stopped:
        break;
    }

    return {};
}

}  // namespace photobook::local_media
