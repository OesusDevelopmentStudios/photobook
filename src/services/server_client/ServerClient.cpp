/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "ServerClient.hpp"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

#include "hlp/ApiJson.hpp"
#include "hlp/DownloadFiles.hpp"
#include "hlp/ProblemDetails.hpp"
#include "utils/FreeFilePath.hpp"

namespace
{

using namespace photobook::server_client;

const QString apiPath = QStringLiteral("/api/v1");

// An API path (after /api/v1) under the server's URL, which may have a path of its own, e.g. behind a proxy.
QUrl urlUnder(const QUrl& serverUrl, const QString& path, const QUrlQuery& query)
{
    QUrl url = serverUrl;
    QString basePath = url.path();
    while (basePath.endsWith(QLatin1Char('/')))
    {
        basePath.chop(1);
    }

    url.setPath(basePath + apiPath + path);
    url.setQuery(query);
    url.setFragment(QString());
    return url;
}

// A URL the server sent as /api/v1/…, under the server's URL as this client reaches it.
QUrl absoluteApiUrl(const QUrl& serverUrl, const QUrl& sent)
{
    const QString path = sent.path();
    return urlUnder(serverUrl, path.startsWith(apiPath) ? path.mid(apiPath.size()) : path, QUrlQuery(sent));
}

// A failure on this computer, not the server's
ApiError localError(const QString& code, const QString& title, const QString& detail)
{
    ApiError error;
    error.code = code;
    error.title = title;
    error.detail = detail;
    return error;
}

constexpr int statusOk = 200;
constexpr int statusCreated = 201;
constexpr int statusNoContent = 204;

// The answer as parse() reads it, if it has the expected status; otherwise the error it stands for.
template <typename Parse>
auto jsonAnswer(const HttpResponse& response, int expectedStatus, Parse parse) -> decltype(parse(QJsonValue()))
{
    if (response.status != expectedStatus)
    {
        return std::unexpected(apiErrorFrom(response));
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(response.body, &parseError);
    if (parseError.error != QJsonParseError::NoError)
    {
        return std::unexpected(invalidResponse(QStringLiteral("not JSON: %1").arg(parseError.errorString())));
    }

    return parse(document.isArray() ? QJsonValue(document.array()) : QJsonValue(document.object()));
}

Result<void> emptyAnswer(const HttpResponse& response, int expectedStatus)
{
    if (response.status != expectedStatus)
    {
        return std::unexpected(apiErrorFrom(response));
    }

    return {};
}

Result<QByteArray> binaryAnswer(const HttpResponse& response, int expectedStatus)
{
    if (response.status != expectedStatus)
    {
        return std::unexpected(apiErrorFrom(response));
    }

    return response.body;
}

// QUrlQuery leaves "+" as it is, but the server reads it as a space: a search for c++ must arrive as c++.
QString queryValue(const QString& value)
{
    return QString(value).replace(QLatin1Char('+'), QStringLiteral("%2B"));
}

QString sortName(SortBy sortBy)
{
    switch (sortBy)
    {
    case SortBy::ImportedAt:
        return QStringLiteral("imported_at");
    case SortBy::Random:
        return QStringLiteral("random");
    case SortBy::Album:
        return QStringLiteral("album");
    case SortBy::TakenAt:
        break;
    }

    return QStringLiteral("taken_at");
}

void addAlbum(QUrlQuery& parameters, const MediaQuery& query)
{
    if (!query.album.isEmpty())
    {
        parameters.addQueryItem(QStringLiteral("album"), queryValue(query.album));
    }
}

QString mediaFilePath(int mediaId)
{
    return QStringLiteral("/media/%1/file").arg(mediaId);
}

// Set decoded: QUrl encodes the tag's spaces, "#" and "?".
QString albumSortName(AlbumSortBy sortBy)
{
    switch (sortBy)
    {
    case AlbumSortBy::TakenAt:
        return QStringLiteral("taken_at");
    case AlbumSortBy::MediaCount:
        return QStringLiteral("media_count");
    case AlbumSortBy::Name:
        return QStringLiteral("name");
    case AlbumSortBy::LastChanged:
        break;
    }

    return QStringLiteral("last_changed");
}

QString albumPath(const QString& tag)
{
    return QStringLiteral("/albums/%1").arg(tag);
}

QJsonArray idsJson(const QList<int>& ids)
{
    QJsonArray array;
    for (const int id : ids)
    {
        array.append(id);
    }

    return array;
}

QJsonObject tagChangesJson(const TagChanges& changes)
{
    return {
        {QStringLiteral("add_tags"), QJsonArray::fromStringList(changes.addTags)},
        {QStringLiteral("remove_tags"), QJsonArray::fromStringList(changes.removeTags)},
    };
}

// An album's, as AlbumChanges has it: without it the rating stays, null takes a chosen one off
void addRating(QJsonObject& body, const std::optional<QString>& rating)
{
    if (rating.has_value())
    {
        body.insert(QStringLiteral("rating"), rating->isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(*rating));
    }
}

QByteArray uploadMetadataJson(const MediaUpload& upload)
{
    QJsonObject metadata{
        {QStringLiteral("original_filename"), upload.originalFilename},
        {QStringLiteral("tags"), QJsonArray::fromStringList(upload.tags)},
    };
    if (!upload.sha256.isEmpty())
    {
        metadata.insert(QStringLiteral("client_sha256"), upload.sha256);
    }

    if (upload.fileModified.has_value())
    {
        // The server takes the time as it is, as the photo's date: so the local clock time, without a zone.
        const QString localTime = upload.fileModified->toLocalTime().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss"));
        metadata.insert(QStringLiteral("file_mtime"), localTime);
    }

    return QJsonDocument(metadata).toJson(QJsonDocument::Compact);
}

}  // namespace

namespace photobook::server_client
{

ServerClient::ServerClient(const QUrl& serverUrl, std::shared_ptr<HttpTransport> transport)
    : m_serverUrl(serverUrl)
    , m_transport(std::move(transport))
{}

void ServerClient::setToken(const QString& token)
{
    m_token = token;
}

QFuture<Result<ServerInfo>> ServerClient::serverInfo()
{
    return send("GET", QStringLiteral("/server/info")).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, serverInfoFrom);
    });
}

QFuture<Result<Login>> ServerClient::logIn(const QString& username, const QString& password, const QString& deviceName)
{
    const QJsonObject body{
        {QStringLiteral("username"), username},
        {QStringLiteral("password"), password},
        {QStringLiteral("device_name"), deviceName},
    };
    return send("POST", QStringLiteral("/auth/tokens"), body).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusCreated, loginFrom);
    });
}

QFuture<Result<UserSummary>> ServerClient::currentUser()
{
    return send("GET", QStringLiteral("/auth/me")).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, currentUserFrom);
    });
}

QFuture<Result<QList<DeviceToken>>> ServerClient::devices()
{
    return send("GET", QStringLiteral("/auth/tokens")).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, devicesFrom);
    });
}

QFuture<Result<void>> ServerClient::revokeDevice(int tokenId)
{
    return send("DELETE", QStringLiteral("/auth/tokens/%1").arg(tokenId)).then([](const HttpResponse& response) {
        return emptyAnswer(response, statusNoContent);
    });
}

QFuture<Result<MediaPage>> ServerClient::searchMedia(const MediaQuery& query)
{
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("q"), queryValue(query.text));
    addAlbum(parameters, query);
    if (query.variantsOf.has_value())
    {
        parameters.addQueryItem(QStringLiteral("variants_of"), QString::number(*query.variantsOf));
    }

    parameters.addQueryItem(QStringLiteral("sort"), sortName(query.sortBy));
    parameters.addQueryItem(QStringLiteral("order"),
                            query.order == SortOrder::Ascending ? QStringLiteral("asc") : QStringLiteral("desc"));
    if (query.seed.has_value())
    {
        parameters.addQueryItem(QStringLiteral("seed"), QString::number(*query.seed));
    }

    parameters.addQueryItem(QStringLiteral("limit"), QString::number(query.limit));
    if (!query.cursor.isEmpty())
    {
        parameters.addQueryItem(QStringLiteral("cursor"), queryValue(query.cursor));
    }

    return send("GET", QStringLiteral("/media"), std::nullopt, parameters).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, mediaPageFrom);
    });
}

QFuture<Result<LocalLibrary>> ServerClient::localLibrary(const QString& machineId)
{
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("machine"), machineId);
    return send("GET", QStringLiteral("/server/local"), std::nullopt, parameters)
        .then([](const HttpResponse& response) { return jsonAnswer(response, statusOk, localLibraryFrom); });
}

QFuture<Result<Media>> ServerClient::media(int mediaId)
{
    return send("GET", QStringLiteral("/media/%1").arg(mediaId)).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, mediaFrom);
    });
}

QFuture<Result<Media>> ServerClient::uploadMedia(const MediaUpload& upload)
{
    const QFileInfo file(upload.filePath);
    if (!file.isFile() || !file.isReadable())
    {
        const ApiError error = localError(fileUnreadableCode, QStringLiteral("Cannot read the file"), upload.filePath);
        return QtFuture::makeReadyValueFuture(Result<Media>(std::unexpected(error)));
    }

    MultipartForm form;
    form.fields.emplaceBack("metadata", uploadMetadataJson(upload));
    form.fileField = "file";
    form.filePath = upload.filePath;
    form.fileName = upload.originalFilename;
    if (upload.onProgress)
    {
        form.onProgress = [onProgress = upload.onProgress](qint64 bytesSent, qint64 bytesTotal) {
            if (bytesTotal > 0)  // unknown until the body is ready
            {
                onProgress(static_cast<double>(bytesSent) / static_cast<double>(bytesTotal));
            }
        };
    }

    return sendForm(QStringLiteral("/media"), form).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusCreated, mediaFrom);
    });
}

QFuture<Result<QList<Media>>> ServerClient::changeMediaTags(const QList<int>& mediaIds, const TagChanges& changes)
{
    QJsonObject body = tagChangesJson(changes);
    body.insert(QStringLiteral("media_ids"), idsJson(mediaIds));
    return send("POST", QStringLiteral("/media/bulk-tags"), body).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, mediaListFrom);
    });
}

QFuture<Result<QByteArray>> ServerClient::mediaFile(int mediaId)
{
    return send("GET", mediaFilePath(mediaId)).then([](const HttpResponse& response) {
        return binaryAnswer(response, statusOk);
    });
}

QFuture<Result<void>>
ServerClient::moveInAlbum(const QString& album, const QList<int>& mediaIds, std::optional<int> beforeMediaId)
{
    const QJsonObject body{{QStringLiteral("media_ids"), idsJson(mediaIds)},
                           {QStringLiteral("before_media_id"),
                            beforeMediaId.has_value() ? QJsonValue(*beforeMediaId) : QJsonValue(QJsonValue::Null)}};
    return send("POST", albumPath(album) + QStringLiteral("/order"), body).then([](const HttpResponse& response) {
        return emptyAnswer(response, statusNoContent);
    });
}

QFuture<Result<Album>> ServerClient::changeAlbum(const QString& album, const AlbumChanges& changes)
{
    QJsonObject body = tagChangesJson(changes.tags);
    if (changes.tag.has_value())
    {
        body.insert(QStringLiteral("tag"), *changes.tag);
    }

    if (changes.name.has_value())
    {
        body.insert(QStringLiteral("name"), *changes.name);
    }

    addRating(body, changes.rating);

    return send("PATCH", albumPath(album), body).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, albumDetailsFrom);
    });
}

QFuture<Result<QList<Album>>>
ServerClient::changeAlbums(const QStringList& albums, const TagChanges& tags, const std::optional<QString>& rating)
{
    QJsonObject body = tagChangesJson(tags);
    body.insert(QStringLiteral("albums"), QJsonArray::fromStringList(albums));
    addRating(body, rating);
    return send("POST", QStringLiteral("/albums/bulk-change"), body).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, albumsFrom);
    });
}

QFuture<Result<Album>> ServerClient::createAlbum(const NewAlbum& album)
{
    QJsonObject body{{QStringLiteral("tag"), album.tag},
                     {QStringLiteral("tags"), QJsonArray::fromStringList(album.tags)}};
    if (!album.name.isEmpty())
    {
        body.insert(QStringLiteral("name"), album.name);
    }

    return send("POST", QStringLiteral("/albums"), body).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusCreated, albumDetailsFrom);
    });
}

QFuture<Result<int>> ServerClient::deleteMedia(const QList<int>& mediaIds)
{
    const QJsonObject body{{QStringLiteral("media_ids"), idsJson(mediaIds)}};
    return send("POST", QStringLiteral("/media/bulk-delete"), body).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, deletedCountFrom);
    });
}

QFuture<Result<QList<Media>>> ServerClient::mediaVariants(int mediaId)
{
    return send("GET", QStringLiteral("/media/%1/variants").arg(mediaId)).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, mediaListFrom);
    });
}

QFuture<Result<QList<Media>>> ServerClient::linkVariants(const QList<int>& mediaIds)
{
    const QJsonObject body{{QStringLiteral("media_ids"), idsJson(mediaIds)}};
    return send("POST", QStringLiteral("/media/variants"), body).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, mediaListFrom);
    });
}

QFuture<Result<QList<Media>>> ServerClient::putVariantFirst(int mediaId)
{
    return send("POST", QStringLiteral("/media/%1/variants/first").arg(mediaId)).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, mediaListFrom);
    });
}

QFuture<Result<void>> ServerClient::unlinkVariant(int mediaId)
{
    return send("POST", QStringLiteral("/media/%1/variants/unlink").arg(mediaId))
        .then([](const HttpResponse& response) { return emptyAnswer(response, statusNoContent); });
}

QFuture<Result<QString>> ServerClient::download(const Media& media,
                                                const QString& folder,
                                                std::function<void(qint64, qint64)> onProgress,
                                                std::stop_token stopToken)
{
    const QString name = downloadName(media);
    const QString partPath = utils::freeFilePath(folder, name) + QStringLiteral(".part");
    HttpRequest request = requestTo("GET", mediaFilePath(media.id), {});
    request.sink = FileSink{partPath, std::move(onProgress), stopToken};
    return m_transport->send(request).then([folder, name, partPath, stopToken](const HttpResponse& response) {
        const auto failed = [&partPath](const ApiError& error) -> Result<QString> {
            QFile::remove(partPath);
            return std::unexpected(error);
        };
        if (stopToken.stop_requested())
        {
            return failed(localError(downloadStoppedCode, QStringLiteral("Download stopped"), partPath));
        }

        if (!response.fileError.isEmpty())
        {
            return failed(localError(fileUnwritableCode,
                                     QStringLiteral("Cannot write the file"),
                                     QStringLiteral("%1: %2").arg(partPath, response.fileError)));
        }

        if (response.status != statusOk || !response.networkError.isEmpty())
        {
            return failed(apiErrorFrom(response));
        }

        // Taken again, the name chosen at the start is not overwritten: another download may have finished meanwhile.
        QString target = partPath.chopped(QStringLiteral(".part").size());
        if (QFileInfo::exists(target))
        {
            target = utils::freeFilePath(folder, name);
        }

        if (!QFile::rename(partPath, target))
        {
            return failed(localError(fileUnwritableCode, QStringLiteral("Cannot rename the file"), partPath));
        }

        return Result<QString>(target);
    });
}

QFuture<Result<Media>> ServerClient::rotateImage(int mediaId, int clockwiseDegrees)
{
    const QJsonObject body{{QStringLiteral("degrees"), clockwiseDegrees}};
    return send("POST", QStringLiteral("/media/%1/rotation").arg(mediaId), body).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, mediaFrom);
    });
}

QFuture<Result<bool>> ServerClient::canRotateImage(int mediaId)
{
    return send("GET", QStringLiteral("/media/%1/rotation").arg(mediaId)).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, rotationSupportFrom);
    });
}

QUrl ServerClient::fileUrl(const Media& media) const
{
    return absoluteApiUrl(m_serverUrl, media.fileLink);
}

QUrl ServerClient::thumbnailUrl(const QUrl& thumbnailLink, ThumbnailSize size) const
{
    QUrl url = absoluteApiUrl(m_serverUrl, thumbnailLink);
    QUrlQuery parameters(url);
    parameters.addQueryItem(QStringLiteral("size"), QString::number(static_cast<int>(size)));
    url.setQuery(parameters);
    return url;
}

QFuture<Result<QList<TagCount>>> ServerClient::tags(const QString& prefix, const QString& namespaceName, int limit)
{
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("prefix"), queryValue(prefix));
    if (!namespaceName.isEmpty())
    {
        parameters.addQueryItem(QStringLiteral("namespace"), queryValue(namespaceName));
    }

    parameters.addQueryItem(QStringLiteral("limit"), QString::number(limit));
    return send("GET", QStringLiteral("/tags"), std::nullopt, parameters).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, tagCountsFrom);
    });
}

QFuture<Result<QList<TagCount>>> ServerClient::mediaTagCounts(int mediaId)
{
    return send("GET", QStringLiteral("/media/%1/tag-counts").arg(mediaId)).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, tagCountsFrom);
    });
}

QFuture<Result<StreamUrl>> ServerClient::streamUrl(int mediaId)
{
    return send("POST", QStringLiteral("/media/%1/stream").arg(mediaId))
        .then([serverUrl = m_serverUrl](const HttpResponse& response) -> Result<StreamUrl> {
            Result<StreamUrl> stream = jsonAnswer(response, statusOk, streamUrlFrom);
            if (stream.has_value())
            {
                stream->url = absoluteApiUrl(serverUrl, stream->url);
            }

            return stream;
        });
}

QFuture<Result<Storyboard>> ServerClient::storyboard(int mediaId)
{
    return send("GET", QStringLiteral("/media/%1/storyboard").arg(mediaId))
        .then([serverUrl = m_serverUrl](const HttpResponse& response) -> Result<Storyboard> {
            Result<Storyboard> storyboard = jsonAnswer(response, statusOk, storyboardFrom);
            if (storyboard.has_value())
            {
                storyboard->spriteUrl = absoluteApiUrl(serverUrl, storyboard->spriteUrl);
            }

            return storyboard;
        });
}

QFuture<Result<QList<Album>>> ServerClient::albums(const AlbumQuery& query)
{
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("q"), queryValue(query.text));
    parameters.addQueryItem(QStringLiteral("sort"), albumSortName(query.sortBy));
    parameters.addQueryItem(QStringLiteral("order"),
                            query.order == SortOrder::Ascending ? QStringLiteral("asc") : QStringLiteral("desc"));
    return send("GET", QStringLiteral("/albums"), std::nullopt, parameters).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, albumsFrom);
    });
}

QFuture<Result<Album>> ServerClient::album(const QString& tag)
{
    return send("GET", albumPath(tag)).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, albumDetailsFrom);
    });
}

QFuture<Result<QList<TagCount>>> ServerClient::albumTags(const QString& prefix, const QString& namespaceName, int limit)
{
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("prefix"), queryValue(namespaceName + QLatin1Char(':') + prefix));
    parameters.addQueryItem(QStringLiteral("limit"), QString::number(limit));
    return send("GET", QStringLiteral("/album-tags"), std::nullopt, parameters).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, albumTagCountsFrom);
    });
}

QFuture<Result<QList<Namespace>>> ServerClient::albumNamespaces()
{
    return send("GET", QStringLiteral("/album-namespaces")).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, namespacesFrom);
    });
}

QFuture<Result<QList<Namespace>>> ServerClient::namespaces()
{
    return send("GET", QStringLiteral("/namespaces")).then([](const HttpResponse& response) {
        return jsonAnswer(response, statusOk, namespacesFrom);
    });
}

QFuture<HttpResponse> ServerClient::send(const QByteArray& method,
                                         const QString& path,
                                         const std::optional<QJsonObject>& body,
                                         const QUrlQuery& query) const
{
    HttpRequest request = requestTo(method, path, query);
    if (body.has_value())
    {
        request.headers.emplaceBack("Content-Type", "application/json");
        request.body = QJsonDocument(*body).toJson(QJsonDocument::Compact);
    }

    return m_transport->send(request);
}

QFuture<HttpResponse> ServerClient::sendForm(const QString& path, const MultipartForm& form) const
{
    HttpRequest request = requestTo("POST", path, {});
    request.form = form;  // the transport sets the multipart Content-Type with its boundary
    return m_transport->send(request);
}

HttpRequest ServerClient::requestTo(const QByteArray& method, const QString& path, const QUrlQuery& query) const
{
    HttpRequest request;
    request.method = method;
    request.url = endpointUrl(path, query);
    request.headers.emplaceBack("Accept", "application/json");  // also for files: errors come as JSON
    if (!m_token.isEmpty())
    {
        request.headers.emplaceBack("Authorization", "Bearer " + m_token.toUtf8());
    }

    return request;
}

QUrl ServerClient::endpointUrl(const QString& path, const QUrlQuery& query) const
{
    return urlUnder(m_serverUrl, path, query);
}

}  // namespace photobook::server_client
