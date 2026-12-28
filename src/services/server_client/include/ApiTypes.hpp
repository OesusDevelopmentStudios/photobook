/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <expected>
#include <functional>
#include <optional>

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace photobook::server_client
{

constexpr int maximumChangedItems = 1000;  // the most the server changes at once: tags, order, variants, deleting

// Error codes made by the client itself; every other code comes from the server.
inline const QString networkErrorCode = QStringLiteral("network_error");        // no answer, e.g. offline
inline const QString invalidResponseCode = QStringLiteral("invalid_response");  // not what the API promises
inline const QString fileUnreadableCode = QStringLiteral("file_unreadable");    // an upload's file, on this computer
inline const QString fileUnwritableCode = QStringLiteral("file_unwritable");    // a download's file, on this computer
inline const QString downloadStoppedCode = QStringLiteral("download_stopped");  // the caller stopped it

// Why a request failed: the server's Problem Details (RFC 9457), or a network or response error. The app
// branches on `code` (e.g. "duplicate_media"), never on the title.
struct ApiError
{
    int httpStatus = 0;  // 0 if no answer arrived
    QString code;
    QString title;
    QString detail;
    QJsonObject problem;  // the whole answer, for fields that only some codes have
};

template <typename T> using Result = std::expected<T, ApiError>;

// A newer photobook-db release, from the server's own daily check
struct ServerUpdate
{
    QString version;
    bool sameLine = true;  // false: a new 0.x line, which apps of this line cannot connect to
    QUrl releaseUrl;
};

struct ServerInfo
{
    QString name;
    QString version;
    int apiVersion = 0;
    bool setupRequired = false;  // no admin account yet: the server must be set up in a browser first
    bool videoSupport = false;   // it has FFmpeg, so it takes videos
    std::optional<ServerUpdate> update;
};

struct UserSummary
{
    QString username;
    bool mayDeleteMedia = false;  // any item the user can see; set by the admin
};

struct Login
{
    QString token;  // the only time the token is available; store it safely
    UserSummary user;
};

// A logged-in device of the current user
struct DeviceToken
{
    int tokenId = 0;
    QString deviceName;
    bool isCurrent = false;  // the token this app is using
};

enum class TakenAtSource
{
    Exif,
    Container,   // a video's own recording time
    FileMtime,   // the file's modification time, as the uploading client saw it
    ImportTime,  // none of them was known
};

enum class MediaKind
{
    Image,
    Video,
};

struct Media
{
    int id = 0;
    QString sha256;
    QString originalFilename;
    QString storagePath;  // relative to the server's library folder
    QString mimeType;
    int width = 0;  // as it is shown, after an image's EXIF orientation
    int height = 0;
    qint64 fileSize = 0;
    QDateTime takenAt;  // local wall-clock time where the photo was taken, without a time zone
    TakenAtSource takenAtSource = TakenAtSource::ImportTime;
    // As the image's file names them; empty where it does not, and for videos
    QString cameraMake;
    QString cameraModel;
    QString software;
    QDateTime importedAt;  // UTC
    QStringList tags;      // sorted by namespace, then name, e.g. "category:photo"
    QStringList autoTags;  // those of tags the server added itself
    int revision = 0;      // grows when the file changes, e.g. a saved rotation
    QUrl fileLink;         // as the server sends it, with the revision; ServerClient::fileUrl() resolves it
    QUrl thumbnailLink;    // likewise; ServerClient::thumbnailUrl() adds the size
    MediaKind mediaKind = MediaKind::Image;  // a video's thumbnails show its poster frame
    qint64 durationMs = 0;                   // videos only
    int variantCount = 0;                    // those the user sees, itself included; 0: no other
};

enum class SortBy
{
    TakenAt,
    ImportedAt,
    Random,  // the same order for the same seed, so paging works
    Album,   // as the album MediaQuery::album is ordered, which it needs; ignores the sort order
};

enum class SortOrder
{
    Descending,  // newest first
    Ascending,
};

struct MediaQuery
{
    QString text;                        // the search syntax, e.g. "category:photo -rating:private"; empty: all media
    QString album;                       // an album's tag, without "album:": only its media; empty: any
    std::optional<int> variantsOf = {};  // a media id: only this item and its variants, so what shows for them
    SortBy sortBy = SortBy::TakenAt;
    SortOrder order = SortOrder::Descending;  // ignored for random
    std::optional<qint64> seed;               // for random; without one the server picks it
    int limit = 100;                          // 1 to 500
    QString cursor;                           // nextCursor of the page before; empty: the first page
};

struct MediaPage
{
    QList<Media> items;
    QString nextCursor;        // empty on the last page
    std::optional<int> total;  // over all pages; on the first page only
};

// Where the library is on the server's computer, for a client on that computer
struct LocalLibrary
{
    QString libraryDir;  // a media item's file is there at its storagePath
};

// A video's file without the login token, for a player that cannot send it
struct StreamUrl
{
    QUrl url;  // absolute, under the server's URL; it ends after a while
};

// A video's frames at a fixed interval, in one sprite image filled row by row: previews while scrubbing
struct Storyboard
{
    qint64 intervalMs = 0;  // frame i shows the video at i × intervalMs
    int frameCount = 0;
    QSize frameSize;
    int columns = 0;
    QUrl spriteUrl;  // absolute, under the server's URL; loading it needs the login token
};

struct TagChanges
{
    QStringList addTags;  // created when unknown; in a one-tag-per-item namespace a new tag replaces the old
    QStringList removeTags;
};

struct MediaUpload
{
    QString filePath;  // read from disk while it is sent
    QString originalFilename;
    std::optional<QDateTime> fileModified;  // sent as local wall-clock time, the date used without EXIF
    QString sha256;                         // hex; the server refuses the file if it arrived different
    QStringList tags;
    std::function<void(double share)> onProgress;  // how much of the file is sent, 0 to 1; may be left empty
};

enum class ThumbnailSize
{
    Small = 256,  // longest side in pixels
    Large = 1024,
};

// The media with one album: tag
struct Album
{
    QString tag;                  // without "album:", e.g. "vacation_2015"; for MediaQuery::album
    QString name;                 // as people call it; albums may share one
    int mediaCount = 0;           // the photos and videos the user may see
    QString rating;               // who may see it; empty: an album without media, open to all
    bool ratingIsChosen = false;  // false: that of its strictest item
    QStringList tags;             // its own, of the album namespaces, e.g. "category:comic"
    QUrl coverThumbnailLink;      // as Media::thumbnailLink, of the album's first item; empty: an album without media
    QDateTime lastChangedAt;      // UTC; when an item was last added to it
    QDateTime takenFrom;          // as Media::takenAt, of its oldest item; invalid for an album without media

    bool operator==(const Album&) const = default;
};

// An album without media yet; it is listed once an item has its tag.
struct NewAlbum
{
    QString tag;            // as typed: the server writes it as a tag ("Summer trip" → "summer_trip")
    QString name = {};      // empty: made from the tag
    QStringList tags = {};  // its own, e.g. "category:comic"

    bool operator==(const NewAlbum&) const = default;
};

enum class AlbumSortBy
{
    LastChanged,  // when an item was last added
    TakenAt,      // the oldest item's date
    MediaCount,
    Name,
};

struct AlbumQuery
{
    QString text =
        {};  // the search syntax over the album tags; a word without namespace also finds part of a name or tag
    AlbumSortBy sortBy = AlbumSortBy::LastChanged;
    SortOrder order = SortOrder::Descending;
};

// What is not given stays.
struct AlbumChanges
{
    std::optional<QString> tag = {};  // its media get this one instead
    std::optional<QString> name = {};
    std::optional<QString> rating = {};  // empty: that of its strictest item
    TagChanges tags = {};
};

struct TagCount
{
    QString tag;         // e.g. "author:sample_artist"
    int mediaCount = 0;  // all photos and videos with it, also ones the user cannot see; an album tag's albums
};

struct Namespace
{
    QString name;
    bool singleValue = false;  // an item has at most one tag in it, e.g. category
    bool isBuiltin = false;
    bool userEditable = true;                  // false: the server alone sets its tags, e.g. meta
    std::optional<QStringList> allowedValues;  // the only names its tags may have, e.g. the ratings; nothing: any
};

}  // namespace photobook::server_client
