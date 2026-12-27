/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <expected>
#include <functional>
#include <memory>

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTemporaryDir>
#include <QUrl>

#include "Connection.hpp"
#include "FileManager.hpp"
#include "Trash.hpp"

namespace photobook::media_actions
{

class MediaActions : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)  // waiting for the server: a download, or a rotation
    // Whether the image last asked about, with one of the checks below, can be turned without losing anything
    Q_PROPERTY(bool rotationSavable READ isRotationSavable NOTIFY rotationSavableChanged)

public:
    MediaActions(connection::Connection* connection,
                 std::unique_ptr<FileManager> fileManager,
                 std::unique_ptr<local_media::Trash> trash,
                 QObject* parent = nullptr);
    ~MediaActions() override;

    // The file's URL, so pasting into a file manager copies the file; an image also as decoded and its file as it
    // is (e.g. image/jpeg, so a GIF keeps its frames), for pasting into an image editor.
    void copyLocalFile(const QString& filePath);
    // From a server on this computer as copyLocalFile() from its library folder; from another server an image
    // without the URL once downloaded, and a video not at all (it is downloaded instead).
    void copyLibraryMedia(const server_client::Media& media);

    // shareReady() once the file is on this computer: at once, or for an image from another server once downloaded. A
    // video from another server is not shared: it is downloaded instead.
    void shareLocalFile(const QString& filePath, const QString& target);
    void shareLibraryMedia(const server_client::Media& media, const QString& target);

    Q_INVOKABLE void openContainingFolder(const QString& filePath);
    // A local file, where the desktop's trash can restore it: movedToTrash(), or failed() with the reason
    void moveToTrash(const QString& filePath);

    // Each sets rotationSavable, for a library image maybe only once the server has answered. Only the first one counts
    // until forgetRotationCheck(), which belongs before each other image, or the same one changed.
    void checkLocalRotation(const QString& filePath);
    void checkLibraryRotation(const server_client::Media& image);
    void forgetRotationCheck();
    // Clockwise by 90, 180 or 270 degrees from how it is shown now
    void saveLocalRotation(const QString& filePath, int clockwiseDegrees);
    // Done by the server: libraryRotationSaved() with the image as it is then
    void saveLibraryRotation(int imageId, int clockwiseDegrees);

    bool isBusy() const;
    bool isRotationSavable() const;

Q_SIGNALS:
    void busyChanged();
    void rotationSavableChanged();
    void copied(bool video);
    void shareReady(const QString& target, const QUrl& file, const QString& mimeType);  // target as it was asked for
    void movedToTrash(const QString& filePath);
    void rotationSaved();  // after either kind; a library image's comes after libraryRotationSaved()
    void libraryRotationSaved(const server_client::Media& image);
    void failed(const QString& message);

private:
    // False if the bytes are not an image
    bool copyToClipboard(const QByteArray& file, const QString& mimeType, const QString& filePath);
    // Of an image on another server, handed over if it arrives
    void downloadImage(const server_client::Media& image, std::function<void(const QByteArray&)> handOver);
    // The path of the file kept for sharing
    std::expected<QString, QString> keepForSharing(const server_client::Media& image, const QByteArray& file);
    void setBusy(bool busy);
    void setRotationSavable(bool savable);

    connection::Connection* m_connection;
    std::unique_ptr<FileManager> m_fileManager;
    std::unique_ptr<local_media::Trash> m_trash;
    std::unique_ptr<QTemporaryDir> m_sharedFiles;  // removed on quitting: a target may read a file long after
    bool m_busy = false;
    bool m_rotationChecked = false;
    bool m_rotationSavable = false;
    int m_rotationCheck = 0;  // an answer to an earlier one is too late
};

}  // namespace photobook::media_actions
