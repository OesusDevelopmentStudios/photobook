/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QJsonValue>
#include <QList>

#include "ApiTypes.hpp"

namespace photobook::server_client
{

// The API's JSON answers as the client's types. Anything missing or of the wrong type gives an
// invalid_response error that names the field.
Result<ServerInfo> serverInfoFrom(const QJsonValue& json);
Result<LocalLibrary> localLibraryFrom(const QJsonValue& json);
Result<StreamUrl> streamUrlFrom(const QJsonValue& json);    // url as the server sends it, relative
Result<Storyboard> storyboardFrom(const QJsonValue& json);  // sprite as the server sends it, relative
Result<bool> rotationSupportFrom(const QJsonValue& json);
Result<Login> loginFrom(const QJsonValue& json);
Result<int> deletedCountFrom(const QJsonValue& json);
Result<UserSummary> currentUserFrom(const QJsonValue& json);
Result<QList<DeviceToken>> devicesFrom(const QJsonValue& json);
Result<Media> mediaFrom(const QJsonValue& json);
Result<MediaPage> mediaPageFrom(const QJsonValue& json);
Result<QList<Media>> mediaListFrom(const QJsonValue& json);  // {"items": [...]}
Result<QList<TagCount>> tagCountsFrom(const QJsonValue& json);
Result<QList<TagCount>> albumTagCountsFrom(const QJsonValue& json);
Result<Album> albumDetailsFrom(const QJsonValue& json);  // of one album
Result<QList<Album>> albumsFrom(const QJsonValue& json);
Result<QList<Namespace>> namespacesFrom(const QJsonValue& json);

}  // namespace photobook::server_client
