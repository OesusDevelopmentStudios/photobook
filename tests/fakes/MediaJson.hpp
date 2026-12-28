/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <optional>

#include "fakes/FakeServer.hpp"

namespace photobook::fakes
{

inline server_client::HttpResponse jsonResponse(int status, const QJsonObject& json)
{
    return response(status, QJsonDocument(json).toJson(QJsonDocument::Compact));
}

inline QJsonObject mediaLinksJson(int mediaId, int revision = 0)
{
    const QString base = QStringLiteral("/api/v1/media/%1").arg(mediaId);
    const QString rev = revision > 0 ? QStringLiteral("?rev=%1").arg(revision) : QString();
    return {
        {QStringLiteral("self"), base},
        {QStringLiteral("file"), QString(base + QStringLiteral("/file") + rev)},
        {QStringLiteral("thumbnail"), QString(base + QStringLiteral("/thumbnail") + rev)},
    };
}

// With everything the client reads, e.g. original_filename "photo_7.jpg"
inline QJsonObject imageJson(int mediaId)
{
    const QString moment = QStringLiteral("2026-11-15T19:22:03Z");
    return {
        {QStringLiteral("id"), mediaId},
        {QStringLiteral("sha256"), QStringLiteral("aa")},
        {QStringLiteral("original_filename"), QStringLiteral("photo_%1.jpg").arg(mediaId)},
        {QStringLiteral("storage_path"), QStringLiteral("photo/photo_%1.jpg").arg(mediaId)},
        {QStringLiteral("mime_type"), QStringLiteral("image/jpeg")},
        {QStringLiteral("width"), 40},
        {QStringLiteral("height"), 30},
        {QStringLiteral("file_size"), 1},
        {QStringLiteral("taken_at"), QStringLiteral("2025-07-14T18:03:12")},
        {QStringLiteral("taken_at_source"), QStringLiteral("exif")},
        {QStringLiteral("camera_make"), QJsonValue::Null},
        {QStringLiteral("camera_model"), QJsonValue::Null},
        {QStringLiteral("software"), QJsonValue::Null},
        {QStringLiteral("imported_at"), moment},
        {QStringLiteral("updated_at"), moment},
        {QStringLiteral("tags"), QJsonArray()},
        {QStringLiteral("auto_tags"), QJsonArray()},
        {QStringLiteral("revision"), 0},
        {QStringLiteral("links"), mediaLinksJson(mediaId)},
        {QStringLiteral("media_kind"), QStringLiteral("image")},
        {QStringLiteral("variant_count"), 0},
    };
}

// A video object, e.g. original_filename "video_7.mp4", recorded on 2025-07-14
inline QJsonObject videoJson(int mediaId, qint64 durationMs)
{
    QJsonObject video = imageJson(mediaId);
    video.insert(QStringLiteral("original_filename"), QStringLiteral("video_%1.mp4").arg(mediaId));
    video.insert(QStringLiteral("mime_type"), QStringLiteral("video/mp4"));
    video.insert(QStringLiteral("taken_at_source"), QStringLiteral("container"));
    video.insert(QStringLiteral("media_kind"), QStringLiteral("video"));
    video.insert(QStringLiteral("video"),
                 QJsonObject{{QStringLiteral("duration_ms"), durationMs},
                             {QStringLiteral("video_codec"), QStringLiteral("h264")},
                             {QStringLiteral("audio_codec"), QStringLiteral("aac")},
                             {QStringLiteral("bitrate"), 8120000},
                             {QStringLiteral("frame_rate"), 29.97}});
    return video;
}

// A tag namespace as the server lists it. Like the server's: category is in its path template, weather is no built-in
// namespace, and the server sets the meta tags.
inline QJsonObject
namespaceJson(const QString& name, bool singleValue, const QJsonValue& allowedValues = QJsonValue::Null)
{
    return {
        {QStringLiteral("name"), name},
        {QStringLiteral("single_value"), singleValue},
        {QStringLiteral("is_builtin"), name != QLatin1String("weather")},
        {QStringLiteral("in_path_template"), name == QLatin1String("category")},
        {QStringLiteral("user_editable"), name != QLatin1String("meta")},
        {QStringLiteral("allowed_values"), allowedValues},
    };
}

// An album as the server gives it: named after its tag, as until somebody names it, and rated public by its media,
// the oldest taken in July 2015
inline QJsonObject
albumJson(const QString& tag, int mediaCount, int coverId, const QString& lastChanged, int coverRevision = 0)
{
    return {
        {QStringLiteral("tag"), tag},
        {QStringLiteral("name"), QString(tag).replace(QLatin1Char('_'), QLatin1Char(' '))},
        {QStringLiteral("rating"), QStringLiteral("public")},
        {QStringLiteral("rating_is_chosen"), false},
        {QStringLiteral("tags"), QJsonArray()},
        {QStringLiteral("media_count"), mediaCount},
        {QStringLiteral("cover"),
         QJsonObject{
             {QStringLiteral("id"), coverId},
             {QStringLiteral("thumbnail"), mediaLinksJson(coverId, coverRevision).value(QStringLiteral("thumbnail"))}}},
        {QStringLiteral("last_changed_at"), lastChanged},
        {QStringLiteral("taken_from"), QStringLiteral("2015-07-01T09:30:00")},
        {QStringLiteral("taken_to"), QStringLiteral("2015-07-14T18:00:00")},
    };
}

// A page of a search; an empty cursor: the last page. The server sends the total on the first page only.
inline server_client::HttpResponse
mediaPageJson(const QList<int>& mediaIds, const QString& nextCursor, std::optional<int> total = std::nullopt)
{
    QJsonArray items;
    for (const int mediaId : mediaIds)
    {
        items.append(imageJson(mediaId));
    }

    return jsonResponse(200,
                        {
                            {QStringLiteral("items"), items},
                            {QStringLiteral("next_cursor"),
                             nextCursor.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(nextCursor)},
                            {QStringLiteral("total"), total.has_value() ? QJsonValue(*total) : QJsonValue()},
                        });
}

}  // namespace photobook::fakes
