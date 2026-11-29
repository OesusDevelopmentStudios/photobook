/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>
#include <optional>

#include <QFuture>
#include <QJsonObject>
#include <QString>
#include <QUrl>
#include <QUrlQuery>

#include "ApiTypes.hpp"
#include "HttpTransport.hpp"

namespace photobook::server_client
{

// The photobook-db REST API (version 1): one function per endpoint the app uses. Each returns at once; the
// future finishes with the parsed answer or an ApiError. The functions only talk to the server: storing
// the token, retrying or showing errors is up to their callers. The transport carries the requests.
class ServerClient
{
public:
    // serverUrl e.g. https://photos.example.org or http://raspberrypi.local:8737; a path in it is kept, for a
    // server behind a proxy under e.g. /photobook.
    ServerClient(const QUrl& serverUrl, std::shared_ptr<HttpTransport> transport);

    // Sent with every request; empty: not logged in.
    void setToken(const QString& token);

    // GET /server/info, works without a login
    QFuture<Result<ServerInfo>> serverInfo();

    // GET /server/local: the library folder, if the server runs on this computer. machineId is this computer's
    // app-specific ID (utils/MachineId.hpp); another computer's answer is 404 not_same_machine.
    QFuture<Result<LocalLibrary>> localLibrary(const QString& machineId);

    // POST /auth/tokens: logs this device in. Does not set the token; the caller stores it first.
    QFuture<Result<Login>> logIn(const QString& username, const QString& password, const QString& deviceName);

    // GET /auth/me
    QFuture<Result<CurrentUser>> currentUser();

    // GET /auth/tokens
    QFuture<Result<QList<DeviceToken>>> devices();

    // DELETE /auth/tokens/{id}; revoking the current token logs this app out
    QFuture<Result<void>> revokeDevice(int tokenId);

    // GET /media: one page of the images the user may see; the first page with the total
    QFuture<Result<ImagePage>> searchImages(const ImageQuery& query);

    // GET /media/{id}
    QFuture<Result<Image>> image(int imageId);

    // POST /media. A file the server has already gives the error duplicate_media; its Problem Details
    // carry the server's sha256 and, if the user may see that image, existing_media_id.
    QFuture<Result<Image>> uploadImage(const ImageUpload& upload);

    // PATCH /media/{id}; the server moves the file if a folder-forming tag changed
    QFuture<Result<Image>> changeImageTags(int imageId, const TagChanges& changes);

    // POST /media/bulk-tags: all or nothing; gives every image as it is then, in the order of imageIds
    QFuture<Result<QList<Image>>> changeTagsOfImages(const QList<int>& imageIds, const TagChanges& changes);

    // POST /media/{id}/rotation: turned clockwise by 90, 180 or 270 degrees, saved into the file; the image as
    // the server has it then, with its next revision. A type that cannot be turned without losing quality
    // gives rotation_not_supported.
    QFuture<Result<Image>> rotateImage(int imageId, int clockwiseDegrees);

    // GET /media/{id}/file: the original file
    QFuture<Result<QByteArray>> imageFile(int imageId);

    // Where the file is, for a view that loads it itself; it must send the token too. The server's link carries
    // the revision, so a changed file is a new address and no cache shows the old one.
    QUrl fileUrl(const Image& image) const;

    // Where a thumbnail is, from the image's or an album cover's thumbnail link; as for the file
    QUrl thumbnailUrl(const QUrl& thumbnailLink, ThumbnailSize size) const;

    // GET /tags: tags starting with prefix, most used first. The prefix may name a namespace ("author:sam");
    // namespaceName limits the search to one. The user's restricted tags are never suggested.
    QFuture<Result<QList<TagCount>>> tags(const QString& prefix, const QString& namespaceName = {}, int limit = 20);

    // GET /media/{id}/tag-counts: every tag of the image, in the image's order, with how many images have it
    QFuture<Result<QList<TagCount>>> imageTagCounts(int imageId);

    // POST /media/{id}/stream: a URL to play a video from without the token (Qt Multimedia cannot send it). It works
    // for that video only, until it expires and while this login lasts.
    QFuture<Result<StreamUrl>> streamUrl(int imageId);

    // GET /media/{id}/storyboard: the video's frames for previews while scrubbing. The first request may take a
    // few seconds while the server makes them; 503 storyboard_unavailable if it cannot.
    QFuture<Result<Storyboard>> storyboard(int imageId);

    // GET /albums: the albums with an image the user may see, most recently changed first. Albums with an image
    // the user's hidden filters match are left out, unless includeHidden.
    QFuture<Result<QList<Album>>> albums(bool includeHidden);

    // GET /namespaces
    QFuture<Result<QList<Namespace>>> namespaces();

    // GET /preferences
    QFuture<Result<Preferences>> preferences();

    // PUT /preferences: replaces them all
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
