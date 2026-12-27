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

    // The total comes with the first page only.
    QFuture<Result<MediaPage>> searchMedia(const MediaQuery& query);

    QFuture<Result<Media>> media(int mediaId);

    // A file the server already has gives duplicate_media; its Problem Details carry the server's sha256 and, if the
    // user may see that item, existing_media_id.
    QFuture<Result<Media>> uploadMedia(const MediaUpload& upload);

    // All or nothing; gives every item as it is then, in the order of mediaIds.
    QFuture<Result<QList<Media>>> changeMediaTags(const QList<int>& mediaIds, const TagChanges& changes);

    // clockwiseDegrees: 90, 180 or 270, saved into the file; gives the image with its next revision. A file that cannot
    // be turned without losing something gives rotation_not_supported, which canRotateImage() tells beforehand.
    QFuture<Result<Media>> rotateImage(int mediaId, int clockwiseDegrees);
    QFuture<Result<bool>> canRotateImage(int mediaId);

    // Only with the delete permission (else 403 delete_not_allowed). All or nothing; gives how many were deleted. An
    // admin can bring them back for some days.
    QFuture<Result<int>> deleteMedia(const QList<int>& mediaIds);

    // Variants of each other show as one: the first of those a search finds. Each call gives those the user sees, the
    // first one first; none if there is no other. The order is the same for everyone.
    QFuture<Result<QList<Media>>> mediaVariants(int mediaId);
    // All or nothing. Items that have variants already bring them along; the first of mediaIds becomes the first.
    QFuture<Result<QList<Media>>> linkVariants(const QList<int>& mediaIds);
    QFuture<Result<QList<Media>>> putVariantFirst(int mediaId);
    // Takes this one out; the others stay variants of each other.
    QFuture<Result<void>> unlinkVariant(int mediaId);

    // The media, in this order, just before beforeMediaId in the album, or at its end; the album is its tag without
    // "album:". Media the user cannot see keep their places.
    QFuture<Result<void>>
    moveInAlbum(const QString& album, const QList<int>& mediaIds, std::optional<int> beforeMediaId);
    // For everyone, all or nothing. A new tag takes the media along that the user cannot see; a name nobody chose
    // follows it. Gives the album as it is then, with the tag as the server wrote it ("Summer trip" → "summer_trip");
    // one another album has gives album_exists.
    QFuture<Result<Album>> changeAlbum(const QString& album, const AlbumChanges& changes);
    // Many albums, for everyone, all or nothing; gives each as it is then, in the order of their tags. rating as in
    // AlbumChanges.
    QFuture<Result<QList<Album>>>
    changeAlbums(const QStringList& albums, const TagChanges& tags, const std::optional<QString>& rating);
    // Gives it as the server wrote it; a tag another album has gives album_exists, one of an album the user may not
    // know of invalid_tag.
    QFuture<Result<Album>> createAlbum(const NewAlbum& album);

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
    QUrl fileUrl(const Media& media) const;

    // From a media item's or an album cover's thumbnailLink; it needs the token too
    QUrl thumbnailUrl(const QUrl& thumbnailLink, ThumbnailSize size) const;

    // Most used first. The prefix may name a namespace ("author:sam"); namespaceName limits the search to one. The
    // user's restricted tags are never suggested.
    QFuture<Result<QList<TagCount>>> tags(const QString& prefix, const QString& namespaceName = {}, int limit = 20);

    // In the item's order, with how many media have each
    QFuture<Result<QList<TagCount>>> mediaTagCounts(int mediaId);

    // A URL that plays the video without the token (Qt Multimedia cannot send it): for that video only, until it
    // expires and while this login lasts.
    QFuture<Result<StreamUrl>> streamUrl(int mediaId);

    // The first request may take a few seconds, while the server makes the frames; or 503 storyboard_unavailable.
    QFuture<Result<Storyboard>> storyboard(int mediaId);

    // Those with media the user may see; a search the server cannot read gives invalid_query.
    QFuture<Result<QList<Album>>> albums(const AlbumQuery& query = {});
    QFuture<Result<Album>> album(const QString& tag);  // also one without media

    QFuture<Result<QList<Namespace>>> namespaces();

    // Those of the albums themselves, apart from the media's: with the tags of a namespace that start with the prefix,
    // most used first
    QFuture<Result<QList<Namespace>>> albumNamespaces();
    QFuture<Result<QList<TagCount>>> albumTags(const QString& prefix, const QString& namespaceName, int limit = 20);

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
