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

// Error codes made by the client itself; every other code comes from the server.
inline const QString networkErrorCode = QStringLiteral("network_error");        // no answer, e.g. offline
inline const QString invalidResponseCode = QStringLiteral("invalid_response");  // not what the API promises
inline const QString fileUnreadableCode = QStringLiteral("file_unreadable");    // an upload's file, on this computer
inline const QString fileUnwritableCode = QStringLiteral("file_unwritable");    // a download's file, on this computer
inline const QString downloadStoppedCode = QStringLiteral("download_stopped");  // the caller stopped it

struct FieldError
{
    QString field;  // e.g. "query.limit"
    QString message;
};

// Why a request failed: the server's Problem Details (RFC 9457), or a network or response error. The app
// branches on `code` (e.g. "tag_restricted", "duplicate_media"), never on the title.
struct ApiError
{
    int httpStatus = 0;  // 0 if no answer arrived
    QString code;
    QString title;
    QString detail;
    QList<FieldError> fieldErrors;  // for validation errors
    QJsonObject problem;            // the whole answer, for fields that only some codes have
};

template <typename T> using Result = std::expected<T, ApiError>;

enum class Role
{
    User,
    Admin,
};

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
    int id = 0;
    QString username;
    Role role = Role::User;
    bool mayDeleteMedia = false;  // any item the user can see; set by the admin
};

struct CurrentUser
{
    UserSummary user;
    QStringList restrictedTags;  // search terms; the app refuses these tags before sending anything
};

struct Login
{
    int tokenId = 0;
    QString token;  // the only time the token is available; store it safely
    UserSummary user;
};

// A logged-in device of the current user
struct DeviceToken
{
    int tokenId = 0;
    QString deviceName;
    QDateTime createdAt;  // UTC
    QDateTime lastUsedAt;
    std::optional<QDateTime> expiresAt;  // only web admin logins end by themselves
    bool isCurrent = false;              // the token this app is using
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
    int width = 0;  // as the image is shown, after its EXIF orientation
    int height = 0;
    qint64 fileSize = 0;
    QDateTime takenAt;  // local wall-clock time where the photo was taken, without a time zone
    TakenAtSource takenAtSource = TakenAtSource::ImportTime;
    QDateTime importedAt;  // UTC
    QDateTime updatedAt;
    QStringList tags;    // sorted by namespace, then name, e.g. "category:photo"
    int revision = 0;    // grows when the file changes, e.g. a saved rotation
    QUrl fileLink;       // as the server sends it, with the revision; ServerClient::fileUrl() resolves it
    QUrl thumbnailLink;  // likewise; ServerClient::thumbnailUrl() adds the size
    MediaKind mediaKind = MediaKind::Image;  // a video's thumbnails show its poster frame
    qint64 durationMs = 0;                   // videos only
};

enum class SortBy
{
    TakenAt,
    ImportedAt,
    Random,  // the same order for the same seed, so paging works
    Album,   // the order images were added to MediaQuery::album, which it needs; ignores the sort order
};

enum class SortOrder
{
    Descending,  // newest first
    Ascending,
};

struct MediaQuery
{
    QString text;   // the search syntax, e.g. "category:photo -rating:private"; empty: all images
    QString album;  // an album's name, without "album:": only its images; empty: any image
    SortBy sortBy = SortBy::TakenAt;
    SortOrder order = SortOrder::Descending;  // ignored for random
    std::optional<qint64> seed;               // for random; without one the server picks it
    int limit = 100;                          // 1 to 500
    QString cursor;                           // nextCursor of the page before; empty: the first page
    bool includeHidden = false;               // also what the user's hidden-by-default filters match
};

struct MediaPage
{
    QList<Media> items;
    QString nextCursor;        // empty on the last page
    QString effectiveQuery;    // the query with the hidden filters that were added
    std::optional<int> total;  // over all pages; on the first page only
};

// Where the library is on the server's computer, for a client on that computer
struct LocalLibrary
{
    QString libraryDir;  // an image's file is there at its storagePath
};

// A video's file without the login token, for a player that cannot send it
struct StreamUrl
{
    QUrl url;  // absolute, under the server's URL
    QDateTime expiresAt;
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
    QStringList addTags;  // created when unknown; in a one-tag-per-image namespace a new tag replaces the old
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

// The images with one album: tag
struct Album
{
    QString name;             // of its album: tag, e.g. "vacation_2015"; for MediaQuery::album
    int mediaCount = 0;       // the photos and videos the user may see
    int coverMediaId = 0;     // the album's first image, in the order images were added to it
    QUrl coverThumbnailLink;  // as Media::thumbnailLink
    QDateTime lastChangedAt;  // UTC; when an image was last added to it

    bool operator==(const Album&) const = default;
};

struct TagCount
{
    QString tag;         // e.g. "author:sample_artist"
    int mediaCount = 0;  // all photos and videos with it, also ones the user cannot see
};

struct Namespace
{
    QString name;
    bool singleValue = false;  // an image has at most one tag in it, e.g. category
    bool isBuiltin = false;
    bool inPathTemplate = false;               // its tags form folder names in the server's library
    bool userEditable = true;                  // false: the server alone sets its tags, e.g. meta
    std::optional<QStringList> allowedValues;  // the only names its tags may have, e.g. the ratings; nothing: any
};

struct Preferences
{
    QStringList hiddenFilters;  // search terms hidden unless searched for, e.g. "rating:private"
};

}  // namespace photobook::server_client
