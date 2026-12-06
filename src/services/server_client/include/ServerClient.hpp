/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <stop_token>

#include <QFuture>
#include <QJsonObject>
#include <QString>
#include <QUrl>
#include <QUrlQuery>

#include "ApiTypes.hpp"
#include "HttpTransport.hpp"

namespace photobook::server_client
{

// Each function returns at once; the future finishes with the parsed answer or an ApiError. Storing the token, retrying
// and showing errors are up to the callers.
class ServerClient
{
public:
    // A path in serverUrl is kept, for a server behind a proxy under e.g. /photobook.
    ServerClient(const QUrl& serverUrl, std::shared_ptr<HttpTransport> transport);

    // Sent with every request; empty: not logged in.
    void setToken(const QString& token);

    // Works without a login
    QFuture<Result<ServerInfo>> serverInfo();

    // The library folder, if the server runs on this computer (machineId: utils/MachineId.hpp); another computer gets
    // 404 not_same_machine.
    QFuture<Result<LocalLibrary>> localLibrary(const QString& machineId);

    // Does not set the token; the caller stores it first.
    QFuture<Result<Login>> logIn(const QString& username, const QString& password, const QString& deviceName);

    QFuture<Result<UserSummary>> currentUser();

    QFuture<Result<QList<DeviceToken>>> devices();

    // Revoking the current token logs this app out
    QFuture<Result<void>> revokeDevice(int tokenId);

    // The total comes with the first page only
    QFuture<Result<MediaPage>> searchMedia(const MediaQuery& query);

    QFuture<Result<Media>> media(int mediaId);

    // A file the server already has gives duplicate_media; its Problem Details carry the server's sha256 and, if the
    // user may see that image, existing_media_id.
    QFuture<Result<Media>> uploadMedia(const MediaUpload& upload);

    // The server moves the file if a folder-forming tag changed
    QFuture<Result<Media>> changeMediaTags(int mediaId, const TagChanges& changes);

    // All or nothing; gives every image as it is then, in the order of mediaIds
    QFuture<Result<QList<Media>>> changeTagsOfMedia(const QList<int>& mediaIds, const TagChanges& changes);

    // clockwiseDegrees: 90, 180 or 270, saved into the file; gives the image with its next revision. A type that cannot
    // be turned without losing quality gives rotation_not_supported.
    QFuture<Result<Media>> rotateImage(int mediaId, int clockwiseDegrees);

    // Only with the delete permission (else 403 delete_not_allowed). The server hides it at once; an admin can bring it
    // back for 7 days.
    QFuture<Result<void>> deleteMedia(int mediaId);
    // All or nothing; gives how many were deleted
    QFuture<Result<int>> deleteManyMedia(const QList<int>& mediaIds);

    // The media, in this order, just before beforeMediaId in the album, or at its end; the album is its name without
    // "album:". Media the user cannot see keep their places.
    QFuture<Result<void>>
    moveInAlbum(const QString& album, const QList<int>& mediaIds, std::optional<int> beforeMediaId);
    // For everyone, with the media the user cannot see. Gives the new name as the server wrote it ("Summer trip" →
    // "summer_trip"); a name another album or tag has gives album_exists.
    QFuture<Result<QString>> renameAlbum(const QString& album, const QString& newName);

    QFuture<Result<QByteArray>> mediaFile(int mediaId);

    // The file into folder under the name it was uploaded with (" (2)", " (3)"… added when taken), through
    // "<name>.part" while it arrives; gives the path it got. A failure or a stop request (download_stopped) leaves
    // nothing behind. onProgress: bytes so far and in all (-1 if unknown).
    QFuture<Result<QString>> download(const Media& media,
                                      const QString& folder,
                                      std::function<void(qint64 bytesReceived, qint64 bytesTotal)> onProgress = {},
                                      std::stop_token stopToken = {});

    // Where the file is, for a view that loads it itself; it must send the token too. The server's link carries
    // the revision, so a changed file is a new address and no cache shows the old one.
    QUrl fileUrl(const Media& image) const;

    // From an image's or an album cover's thumbnailLink; it needs the token too
    QUrl thumbnailUrl(const QUrl& thumbnailLink, ThumbnailSize size) const;

    // Most used first. The prefix may name a namespace ("author:sam"); namespaceName limits the search to one. The
    // user's restricted tags are never suggested.
    QFuture<Result<QList<TagCount>>> tags(const QString& prefix, const QString& namespaceName = {}, int limit = 20);

    // In the image's order, with how many images have each
    QFuture<Result<QList<TagCount>>> mediaTagCounts(int mediaId);

    // A URL that plays the video without the token (Qt Multimedia cannot send it): for that video only, until it
    // expires and while this login lasts.
    QFuture<Result<StreamUrl>> streamUrl(int mediaId);

    // The first request may take a few seconds while the server makes the frames; 503 storyboard_unavailable if it
    // cannot.
    QFuture<Result<Storyboard>> storyboard(int mediaId);

    // Most recently changed first; albums with an image the user's hidden filters match are left out unless
    // includeHidden.
    QFuture<Result<QList<Album>>> albums(bool includeHidden);

    QFuture<Result<QList<Namespace>>> namespaces();

    QFuture<Result<Preferences>> preferences();

    // Replaces them all
    QFuture<Result<Preferences>> setPreferences(const Preferences& preferences);

private:
    QFuture<HttpResponse> send(const QByteArray& method,
                               const QString& path,
                               const std::optional<QJsonObject>& body = std::nullopt,
                               const QUrlQuery& query = {}) const;
    QFuture<HttpResponse> sendForm(const QString& path, const MultipartForm& form) const;
    HttpRequest requestTo(const QByteArray& method, const QString& path, const QUrlQuery& query) const;
    QUrl endpointUrl(const QString& path, const QUrlQuery& query) const;

    QUrl m_serverUrl;
    QString m_token;
    std::shared_ptr<HttpTransport> m_transport;
};

}  // namespace photobook::server_client
