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
#include <QUrl>

#include <KLocalizedString>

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

    if (m_busy || media.mediaKind == server_client::MediaKind::Video)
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
    client->mediaFile(media.id).then(
        this, [this, mimeType = media.mimeType](const server_client::Result<QByteArray>& file) {
            setBusy(false);
            if (!file.has_value())
            {
                Q_EMIT failed(i18nc("@info %1 is the reason",
                                    "The image could not be downloaded: %1",
                                    file.error().detail.isEmpty() ? file.error().title : file.error().detail));
                return;
            }

            if (copyToClipboard(*file, mimeType, {}))
            {
                Q_EMIT copied(false);
            }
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

bool MediaActions::canSaveRotation(const QString& mimeType) const
{
    return rotationSavingFor(mimeType) != RotationSaving::NotPossible;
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
                                    image.error().detail.isEmpty() ? image.error().title : image.error().detail));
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

}  // namespace photobook::media_actions
