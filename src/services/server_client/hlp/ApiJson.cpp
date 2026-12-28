/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "hlp/ApiJson.hpp"

#include <QJsonArray>
#include <QJsonObject>

#include "hlp/JsonReader.hpp"
#include "hlp/ProblemDetails.hpp"

namespace
{

using namespace photobook::server_client;

UserSummary userSummaryFrom(JsonReader& reader)
{
    UserSummary user;
    user.username = reader.string(QStringLiteral("username"));
    user.mayDeleteMedia = reader.boolean(QStringLiteral("may_delete_media"));
    return user;
}

DeviceToken deviceTokenFrom(JsonReader& reader)
{
    DeviceToken device;
    device.tokenId = reader.integer(QStringLiteral("id"));
    device.deviceName = reader.string(QStringLiteral("device_name"));
    device.isCurrent = reader.boolean(QStringLiteral("is_current"));
    return device;
}

MediaKind mediaKindFrom(JsonReader& reader)
{
    const QString kind = reader.string(QStringLiteral("media_kind"));
    if (kind == QLatin1String("video"))
    {
        return MediaKind::Video;
    }

    if (kind != QLatin1String("image") && reader.isValid())
    {
        reader.reject(QStringLiteral("media_kind"), QStringLiteral("unknown kind %1").arg(kind));
    }

    return MediaKind::Image;
}

TakenAtSource takenAtSourceFrom(JsonReader& reader)
{
    const QString source = reader.string(QStringLiteral("taken_at_source"));
    if (source == QLatin1String("exif"))
    {
        return TakenAtSource::Exif;
    }

    if (source == QLatin1String("container"))
    {
        return TakenAtSource::Container;
    }

    if (source == QLatin1String("file_mtime"))
    {
        return TakenAtSource::FileMtime;
    }

    if (source != QLatin1String("import_time") && reader.isValid())
    {
        reader.reject(QStringLiteral("taken_at_source"), QStringLiteral("unknown source %1").arg(source));
    }

    return TakenAtSource::ImportTime;
}

Media mediaFieldsFrom(JsonReader& reader)
{
    Media image;
    image.id = reader.integer(QStringLiteral("id"));
    image.sha256 = reader.string(QStringLiteral("sha256"));
    image.originalFilename = reader.string(QStringLiteral("original_filename"));
    image.storagePath = reader.string(QStringLiteral("storage_path"));
    image.mimeType = reader.string(QStringLiteral("mime_type"));
    image.width = reader.integer(QStringLiteral("width"));
    image.height = reader.integer(QStringLiteral("height"));
    image.fileSize = reader.integer64(QStringLiteral("file_size"));
    image.takenAt = reader.wallClockTime(QStringLiteral("taken_at"));
    image.takenAtSource = takenAtSourceFrom(reader);
    image.cameraMake = reader.optionalString(QStringLiteral("camera_make"));
    image.cameraModel = reader.optionalString(QStringLiteral("camera_model"));
    image.software = reader.optionalString(QStringLiteral("software"));
    image.importedAt = reader.dateTime(QStringLiteral("imported_at"));
    image.tags = reader.stringList(QStringLiteral("tags"));
    image.autoTags = reader.stringList(QStringLiteral("auto_tags"));
    image.revision = reader.integer(QStringLiteral("revision"));
    image.variantCount = reader.integer(QStringLiteral("variant_count"));
    JsonReader linksReader(reader.object(QStringLiteral("links")), QStringLiteral("links"));
    image.fileLink = QUrl(linksReader.string(QStringLiteral("file")));
    image.thumbnailLink = QUrl(linksReader.string(QStringLiteral("thumbnail")));
    if (!linksReader.isValid())
    {
        reader.reject(QStringLiteral("links"), linksReader.error());
    }

    image.mediaKind = mediaKindFrom(reader);
    if (image.mediaKind == MediaKind::Video)  // an image's object has no video details
    {
        JsonReader videoReader(reader.object(QStringLiteral("video")), QStringLiteral("video"));
        image.durationMs = videoReader.integer64(QStringLiteral("duration_ms"));
        if (!videoReader.isValid())
        {
            reader.reject(QStringLiteral("video"), videoReader.error());
        }
    }

    return image;
}

TagCount tagCountFrom(JsonReader& reader)
{
    TagCount tagCount;
    tagCount.tag = reader.string(QStringLiteral("tag"));
    tagCount.mediaCount = reader.integer(QStringLiteral("media_count"));
    return tagCount;
}

TagCount albumTagCountFrom(JsonReader& reader)
{
    TagCount tagCount;
    tagCount.tag = reader.string(QStringLiteral("tag"));
    tagCount.mediaCount = reader.integer(QStringLiteral("album_count"));
    return tagCount;
}

Album albumFrom(JsonReader& reader)
{
    Album album;
    album.tag = reader.string(QStringLiteral("tag"));
    album.name = reader.string(QStringLiteral("name"));
    album.mediaCount = reader.integer(QStringLiteral("media_count"));
    album.rating = reader.optionalString(QStringLiteral("rating"));
    album.ratingIsChosen = reader.boolean(QStringLiteral("rating_is_chosen"));
    album.tags = reader.stringList(QStringLiteral("tags"));
    if (!reader.isNull(QStringLiteral("cover")))
    {
        JsonReader coverReader(reader.object(QStringLiteral("cover")));
        album.coverThumbnailLink = QUrl(coverReader.string(QStringLiteral("thumbnail")));
        if (!coverReader.isValid())
        {
            reader.reject(QStringLiteral("cover"), coverReader.error());
        }
    }

    album.lastChangedAt = reader.dateTime(QStringLiteral("last_changed_at"));
    if (!reader.isNull(QStringLiteral("taken_from")))
    {
        album.takenFrom = reader.wallClockTime(QStringLiteral("taken_from"));
    }

    return album;
}

Namespace namespaceFrom(JsonReader& reader)
{
    Namespace info;
    info.name = reader.string(QStringLiteral("name"));
    info.singleValue = reader.boolean(QStringLiteral("single_value"));
    info.isBuiltin = reader.boolean(QStringLiteral("is_builtin"));
    info.userEditable = reader.boolean(QStringLiteral("user_editable"));
    info.allowedValues = reader.optionalStringList(QStringLiteral("allowed_values"));
    return info;
}

template <typename T> Result<T> checked(const JsonReader& reader, T value)
{
    if (!reader.isValid())
    {
        return std::unexpected(invalidResponse(reader.error()));
    }

    return value;
}

// The items of a JSON list, each read by readItem; or the first error, which names the item, e.g. "items[3].id".
template <typename T>
Result<QList<T>> listFrom(const QJsonValue& json, const QString& context, T (*readItem)(JsonReader&))
{
    if (!json.isArray())
    {
        const QString name = context.isEmpty() ? QStringLiteral("the answer") : context;
        return std::unexpected(invalidResponse(QStringLiteral("%1: not a list").arg(name)));
    }

    QList<T> items;
    const QJsonArray array = json.toArray();
    for (qsizetype index = 0; index < array.size(); ++index)
    {
        JsonReader reader(array.at(index).toObject(), QStringLiteral("%1[%2]").arg(context).arg(index));
        const T item = readItem(reader);
        if (!reader.isValid())
        {
            return std::unexpected(invalidResponse(reader.error()));
        }

        items.append(item);
    }

    return items;
}

// For answers of the form {"items": [...]}
template <typename T> Result<QList<T>> itemsFrom(const QJsonValue& json, T (*readItem)(JsonReader&))
{
    return listFrom(json.toObject().value(QStringLiteral("items")), QStringLiteral("items"), readItem);
}

}  // namespace

namespace photobook::server_client
{

Result<ServerInfo> serverInfoFrom(const QJsonValue& json)
{
    JsonReader reader(json.toObject());
    ServerInfo info;
    info.name = reader.string(QStringLiteral("name"));
    info.version = reader.string(QStringLiteral("version"));
    info.apiVersion = reader.integer(QStringLiteral("api_version"));
    info.setupRequired = reader.boolean(QStringLiteral("setup_required"));
    // Missing from old servers, which the app then reports as too old.
    info.videoSupport = json.toObject().value(QStringLiteral("video_support")).toBool();
    // Optional; null when there is none. Anything else is taken as none: it only shows a notice.
    const QJsonObject update = json.toObject().value(QStringLiteral("update")).toObject();
    const QString updateVersion = update.value(QStringLiteral("version")).toString();
    const QUrl releaseUrl(update.value(QStringLiteral("url")).toString());
    if (!updateVersion.isEmpty() && releaseUrl.isValid() && !releaseUrl.isRelative())
    {
        info.update = ServerUpdate{updateVersion, update.value(QStringLiteral("same_line")).toBool(true), releaseUrl};
    }

    return checked(reader, info);
}

Result<Login> loginFrom(const QJsonValue& json)
{
    JsonReader reader(json.toObject());
    Login login;
    login.token = reader.string(QStringLiteral("token"));
    JsonReader userReader(reader.object(QStringLiteral("user")), QStringLiteral("user"));
    login.user = userSummaryFrom(userReader);
    if (!userReader.isValid())
    {
        return std::unexpected(invalidResponse(userReader.error()));
    }

    return checked(reader, login);
}

Result<UserSummary> currentUserFrom(const QJsonValue& json)
{
    JsonReader reader(json.toObject());
    const UserSummary user = userSummaryFrom(reader);
    return checked(reader, user);
}

Result<int> deletedCountFrom(const QJsonValue& json)
{
    JsonReader reader(json.toObject());
    const int deleted = reader.integer(QStringLiteral("deleted"));
    return checked(reader, deleted);
}

Result<QList<DeviceToken>> devicesFrom(const QJsonValue& json)
{
    return itemsFrom(json, deviceTokenFrom);
}

Result<Media> mediaFrom(const QJsonValue& json)
{
    JsonReader reader(json.toObject());
    const Media image = mediaFieldsFrom(reader);
    return checked(reader, image);
}

Result<MediaPage> mediaPageFrom(const QJsonValue& json)
{
    const Result<QList<Media>> items = itemsFrom(json, mediaFieldsFrom);
    if (!items.has_value())
    {
        return std::unexpected(items.error());
    }

    JsonReader reader(json.toObject());
    MediaPage page;
    page.items = *items;
    page.nextCursor = reader.optionalString(QStringLiteral("next_cursor"));  // null on the last page
    page.total = reader.optionalInteger(QStringLiteral("total"));
    return checked(reader, page);
}

Result<LocalLibrary> localLibraryFrom(const QJsonValue& json)
{
    JsonReader reader(json.toObject());
    LocalLibrary library;
    library.libraryDir = reader.string(QStringLiteral("library_dir"));
    return checked(reader, library);
}

Result<bool> rotationSupportFrom(const QJsonValue& json)
{
    JsonReader reader(json.toObject());
    const bool supported = reader.boolean(QStringLiteral("supported"));
    return checked(reader, supported);
}

Result<StreamUrl> streamUrlFrom(const QJsonValue& json)
{
    JsonReader reader(json.toObject());
    StreamUrl stream;
    stream.url = QUrl(reader.string(QStringLiteral("url")));
    return checked(reader, stream);
}

Result<Storyboard> storyboardFrom(const QJsonValue& json)
{
    JsonReader reader(json.toObject());
    Storyboard storyboard;
    storyboard.intervalMs = reader.integer64(QStringLiteral("interval_ms"));
    storyboard.frameCount = reader.integer(QStringLiteral("frame_count"));
    storyboard.frameSize =
        QSize(reader.integer(QStringLiteral("frame_width")), reader.integer(QStringLiteral("frame_height")));
    storyboard.columns = reader.integer(QStringLiteral("columns"));
    storyboard.spriteUrl = QUrl(reader.string(QStringLiteral("sprite")));
    if (reader.isValid() && (storyboard.intervalMs <= 0 || storyboard.frameCount <= 0 || storyboard.columns <= 0))
    {
        reader.reject(QStringLiteral("frame_count"), QStringLiteral("no frames"));
    }

    return checked(reader, storyboard);
}

Result<QList<Media>> mediaListFrom(const QJsonValue& json)
{
    return itemsFrom(json, mediaFieldsFrom);
}

Result<QList<TagCount>> tagCountsFrom(const QJsonValue& json)
{
    return itemsFrom(json, tagCountFrom);
}

Result<QList<TagCount>> albumTagCountsFrom(const QJsonValue& json)
{
    return itemsFrom(json, albumTagCountFrom);
}

Result<Album> albumDetailsFrom(const QJsonValue& json)
{
    JsonReader reader(json.toObject());
    const Album album = albumFrom(reader);
    return checked(reader, album);
}

Result<QList<Album>> albumsFrom(const QJsonValue& json)
{
    return itemsFrom(json, albumFrom);
}

Result<QList<Namespace>> namespacesFrom(const QJsonValue& json)
{
    return itemsFrom(json, namespaceFrom);
}

}  // namespace photobook::server_client
