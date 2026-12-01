/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include <QJsonArray>
#include <QTest>

#include "Connection.hpp"
#include "ServerClient.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/FakeTokenStore.hpp"
#include "fakes/ImageJson.hpp"

namespace photobook::fakes
{

// Logged in from the last run: the keyring keeps a token for serverUrl, which the server knows as the user
// "restrictedUser", restricted from restrictedTags. Not logged in until restoreLogin(), e.g. with logIn().
// With a machine ID it asks whether the server runs on this computer too. An admin may have let the user delete.
inline std::unique_ptr<connection::Connection> keptLoginConnection(const std::shared_ptr<FakeServer>& server,
                                                                   settings::Settings* settings,
                                                                   const QString& serverUrl,
                                                                   const QJsonArray& restrictedTags = {},
                                                                   const QString& machineId = {},
                                                                   bool mayDeleteMedia = false)
{
    server->answer("GET",
                   serverUrl + QStringLiteral("/api/v1/auth/me"),
                   jsonResponse(200,
                                {{QStringLiteral("id"), 2},
                                 {QStringLiteral("username"), QStringLiteral("restrictedUser")},
                                 {QStringLiteral("role"), QStringLiteral("user")},
                                 {QStringLiteral("may_delete_media"), mayDeleteMedia},
                                 {QStringLiteral("restricted_tags"), restrictedTags}}));
    auto keyring = std::make_shared<Keyring>();
    keyring->tokens.insert(serverUrl, QStringLiteral("pk_kept"));
    return std::make_unique<connection::Connection>(
        [server](const QUrl& url) { return std::make_unique<server_client::ServerClient>(url, server); },
        std::make_unique<FakeTokenStore>(keyring),
        settings,
        machineId);
}

inline void logIn(connection::Connection& connection)
{
    connection.restoreLogin();
    QTRY_COMPARE(connection.state(), connection::Connection::State::LoggedIn);
}

}  // namespace photobook::fakes
