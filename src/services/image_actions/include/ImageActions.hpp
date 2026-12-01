/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include <QByteArray>
#include <QObject>
#include <QString>

#include "Connection.hpp"
#include "FileManager.hpp"
#include "Trash.hpp"

namespace photobook::image_actions
{

class ImageActions : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)  // waiting for the server: a download, or a rotation

public:
    ImageActions(connection::Connection* connection,
                 std::unique_ptr<FileManager> fileManager,
                 std::unique_ptr<local_media::Trash> trash,
                 QObject* parent = nullptr);
    ~ImageActions() override;

    // The file's URL, so pasting into a file manager copies the file; an image also as decoded and its file as it
    // is (e.g. image/jpeg, so a GIF keeps its frames), for pasting into an image editor.
    void copyLocalFile(const QString& filePath);
    // From a server on this computer as copyLocalFile() from its library folder; from another server an image
    // without the URL once downloaded, and a video not at all (it is downloaded instead).
    void copyLibraryMedia(const server_client::Media& media);

    Q_INVOKABLE void openContainingFolder(const QString& filePath);
    // A local file, where the desktop's trash can restore it: movedToTrash(), or failed() with the reason
    void moveToTrash(const QString& filePath);

    // Whether the rotation of an image of this type can be saved into its file without losing quality
    Q_INVOKABLE bool canSaveRotation(const QString& mimeType) const;
    // Clockwise by 90, 180 or 270 degrees from how it is shown now
    void saveLocalRotation(const QString& filePath, int clockwiseDegrees);
    // Done by the server: libraryRotationSaved() with the image as it is then
    void saveLibraryRotation(int imageId, int clockwiseDegrees);

    bool isBusy() const;

Q_SIGNALS:
    void busyChanged();
    void copied(bool video);
    void movedToTrash(const QString& filePath);
    void rotationSaved();  // after either kind; a library image's comes after libraryRotationSaved()
    void libraryRotationSaved(const server_client::Media& image);
    void failed(const QString& message);

private:
    // False if the bytes are not an image
    bool copyToClipboard(const QByteArray& file, const QString& mimeType, const QString& filePath);
    void setBusy(bool busy);

    connection::Connection* m_connection;
    std::unique_ptr<FileManager> m_fileManager;
    std::unique_ptr<local_media::Trash> m_trash;
    bool m_busy = false;
};

}  // namespace photobook::image_actions
