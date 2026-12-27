/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "MediaActions.hpp"

#include <memory>

#include <QBuffer>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QMimeData>
#include <QMimeDatabase>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <KLocalizedString>

#include "ErrorMessages.hpp"
#include "hlp/FileRotation.hpp"

namespace photobook::media_actions
{

namespace
{

// Dolphin pastes the file from the URL list, GNOME's file manager from its own format.
void addFileUrl(QMimeData& data, const QString& filePath)
{
    const QUrl url = QUrl::fromLocalFile(filePath);
    data.setUrls({url});
    data.setData(QStringLiteral("x-special/gnome-copied-files"), "copy\n" + url.toEncoded());
}

}  // namespace

MediaActions::MediaActions(connection::Connection* connection,
                           std::unique_ptr<FileManager> fileManager,
                           std::unique_ptr<local_media::Trash> trash,
                           QObject* parent)
    : QObject(parent)
    , m_connection(connection)
    , m_fileManager(std::move(fileManager))
    , m_trash(std::move(trash))
{}

MediaActions::~MediaActions() = default;

void MediaActions::copyLocalFile(const QString& filePath)
{
    const QString mimeType = QMimeDatabase().mimeTypeForFile(filePath).name();
    const bool video = mimeType.startsWith(QLatin1String("video/"));
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
    {
        Q_EMIT failed(video ? i18nc("@info %1 is the reason", "The video could not be read: %1", file.errorString())
                            : i18nc("@info %1 is the reason", "The image could not be read: %1", file.errorString()));
        return;
    }

    if (video)
    {
        auto data = std::make_unique<QMimeData>();
        addFileUrl(*data, filePath);
        QGuiApplication::clipboard()->setMimeData(data.release());  // the clipboard owns it
        Q_EMIT copied(true);
        return;
    }

    if (copyToClipboard(file.readAll(), mimeType, filePath))
    {
        Q_EMIT copied(false);
    }
}

void MediaActions::copyLibraryMedia(const server_client::Media& media)
{
    if (const QString libraryDir = m_connection->localLibraryDir(); !libraryDir.isEmpty())
    {
        copyLocalFile(QDir(libraryDir).filePath(media.storagePath));
        return;
    }

    downloadImage(media, [this, mimeType = media.mimeType](const QByteArray& file) {
        if (copyToClipboard(file, mimeType, {}))
        {
            Q_EMIT copied(false);
        }
    });
}

void MediaActions::shareLocalFile(const QString& filePath, const QString& target)
{
    if (!QFileInfo::exists(filePath))
    {
        Q_EMIT failed(i18nc("@info %1 is a file path", "%1 is no longer there.", filePath));
        return;
    }

    Q_EMIT shareReady(target, QUrl::fromLocalFile(filePath), QMimeDatabase().mimeTypeForFile(filePath).name());
}

void MediaActions::shareLibraryMedia(const server_client::Media& media, const QString& target)
{
    if (const QString libraryDir = m_connection->localLibraryDir(); !libraryDir.isEmpty())
    {
        shareLocalFile(QDir(libraryDir).filePath(media.storagePath), target);
        return;
    }

    downloadImage(media, [this, media, target](const QByteArray& file) {
        const std::expected<QString, QString> filePath = keepForSharing(media, file);
        if (!filePath.has_value())
        {
            Q_EMIT failed(i18nc("@info %1 is the reason", "The image could not be shared: %1", filePath.error()));
            return;
        }

        Q_EMIT shareReady(target, QUrl::fromLocalFile(*filePath), media.mimeType);
    });
}

std::expected<QString, QString> MediaActions::keepForSharing(const server_client::Media& image, const QByteArray& file)
{
    if (m_sharedFiles == nullptr)
    {
        // Not in /tmp: from a Flatpak, the programs that send the file could not see it there.
        const QDir cache(QStandardPaths::writableLocation(QStandardPaths::CacheLocation));
        cache.mkpath(QStringLiteral("."));
        m_sharedFiles = std::make_unique<QTemporaryDir>(cache.filePath(QStringLiteral("share-XXXXXX")));
    }

    // A folder each: names repeat in a library, and an earlier file may still be on its way.
    const QDir folder(m_sharedFiles->filePath(QStringLiteral("%1-%2").arg(image.id).arg(image.revision)));
    folder.mkpath(QStringLiteral("."));
    const QString originalName = QFileInfo(image.originalFilename).fileName();
    QSaveFile saved(folder.filePath(originalName.isEmpty() ? QFileInfo(image.storagePath).fileName() : originalName));
    if (!saved.open(QIODevice::WriteOnly) || saved.write(file) != file.size() || !saved.commit())
    {
        return std::unexpected(saved.errorString());
    }

    return saved.fileName();
}

void MediaActions::downloadImage(const server_client::Media& image, std::function<void(const QByteArray&)> handOver)
{
    if (m_busy || image.mediaKind == server_client::MediaKind::Video)
    {
        return;
    }

    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        Q_EMIT failed(i18nc("@info %1 is the reason",
                            "The image could not be downloaded: %1",
                            i18nc("@info", "Not connected to the server.")));
        return;
    }

    setBusy(true);
    client->mediaFile(image.id).then(
        this, [this, handOver = std::move(handOver)](const server_client::Result<QByteArray>& file) {
            setBusy(false);
            if (!file.has_value())
            {
                const QString reason = server_client::describeError(file.error());
                Q_EMIT failed(i18nc("@info %1 is the reason", "The image could not be downloaded: %1", reason));
                return;
            }

            handOver(*file);
        });
}

void MediaActions::moveToTrash(const QString& filePath)
{
    m_trash->moveToTrash(filePath).then(this, [this, filePath](const std::expected<void, QString>& trashed) {
        if (!trashed.has_value())
        {
            Q_EMIT failed(i18nc("@info %1 is the reason", "It was not moved to the trash: %1", trashed.error()));
            return;
        }

        Q_EMIT movedToTrash(filePath);
    });
}

void MediaActions::openContainingFolder(const QString& filePath)
{
    if (!QFileInfo::exists(filePath))
    {
        Q_EMIT failed(i18nc("@info %1 is a file path", "%1 is no longer there.", filePath));
        return;
    }

    m_fileManager->showFile(filePath).then(this, [this](const std::expected<void, QString>& shown) {
        if (!shown.has_value())
        {
            Q_EMIT failed(i18nc("@info %1 is the reason", "The folder could not be opened: %1", shown.error()));
        }
    });
}

void MediaActions::checkLocalRotation(const QString& filePath)
{
    if (!m_rotationChecked)
    {
        m_rotationChecked = true;
        setRotationSavable(canSaveRotation(filePath, QMimeDatabase().mimeTypeForFile(filePath).name()));
    }
}

void MediaActions::checkLibraryRotation(const server_client::Media& image)
{
    if (m_rotationChecked)
    {
        return;
    }

    m_rotationChecked = true;
    const RotationSaving saving = rotationSavingFor(image.mimeType);
    if (saving != RotationSaving::Pixels)
    {
        setRotationSavable(saving == RotationSaving::OrientationTag);  // nothing gets lost: no need to ask
        return;
    }

    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        return;
    }

    client->canRotateImage(image.id).then(
        this, [this, check = m_rotationCheck](const server_client::Result<bool>& supported) {
            if (check == m_rotationCheck)
            {
                setRotationSavable(supported.value_or(false));  // a server too old to tell might damage the file
            }
        });
}

void MediaActions::forgetRotationCheck()
{
    ++m_rotationCheck;
    m_rotationChecked = false;
    setRotationSavable(false);
}

void MediaActions::saveLocalRotation(const QString& filePath, int clockwiseDegrees)
{
    const QString mimeType = QMimeDatabase().mimeTypeForFile(filePath).name();
    if (const std::expected<void, QString> saved = saveRotation(filePath, mimeType, clockwiseDegrees); !saved)
    {
        Q_EMIT failed(i18nc("@info %1 is the reason", "The rotation could not be saved: %1", saved.error()));
        return;
    }

    Q_EMIT rotationSaved();
}

void MediaActions::saveLibraryRotation(int imageId, int clockwiseDegrees)
{
    if (m_busy)
    {
        return;
    }

    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        Q_EMIT failed(i18nc("@info %1 is the reason",
                            "The rotation could not be saved: %1",
                            i18nc("@info", "Not connected to the server.")));
        return;
    }

    setBusy(true);
    client->rotateImage(imageId, clockwiseDegrees)
        .then(this, [this](const server_client::Result<server_client::Media>& image) {
            setBusy(false);
            if (!image.has_value())
            {
                Q_EMIT failed(i18nc("@info %1 is the reason",
                                    "The rotation could not be saved: %1",
                                    server_client::describeError(image.error())));
                return;
            }

            Q_EMIT libraryRotationSaved(*image);
            Q_EMIT rotationSaved();
        });
}

bool MediaActions::isBusy() const
{
    return m_busy;
}

bool MediaActions::isRotationSavable() const
{
    return m_rotationSavable;
}

bool MediaActions::copyToClipboard(const QByteArray& file, const QString& mimeType, const QString& filePath)
{
    QBuffer buffer;
    buffer.setData(file);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);  // as the viewer shows it, e.g. a portrait photo upright
    const QImage image = reader.read();
    if (image.isNull())
    {
        Q_EMIT failed(i18nc("@info %1 is the reason", "The image could not be copied: %1", reader.errorString()));
        return false;
    }

    auto data = std::make_unique<QMimeData>();
    data->setImageData(image);
    data->setData(mimeType, file);
    if (!filePath.isEmpty())
    {
        addFileUrl(*data, filePath);
    }

    QGuiApplication::clipboard()->setMimeData(data.release());  // the clipboard owns it
    return true;
}

void MediaActions::setBusy(bool busy)
{
    if (busy != m_busy)
    {
        m_busy = busy;
        Q_EMIT busyChanged();
    }
}

void MediaActions::setRotationSavable(bool savable)
{
    if (savable != m_rotationSavable)
    {
        m_rotationSavable = savable;
        Q_EMIT rotationSavableChanged();
    }
}

}  // namespace photobook::media_actions
