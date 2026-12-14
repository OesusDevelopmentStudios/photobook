/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "ServerClientFactory.hpp"

#include "impl/QtHttpTransport.hpp"

namespace photobook::server_client
{

std::unique_ptr<ServerClient> createServerClient(const QUrl& serverUrl)
{
    return std::make_unique<ServerClient>(serverUrl, std::make_shared<QtHttpTransport>());
}

ServerClientFactory createServerClientFactory()
{
    return [transport = std::make_shared<QtHttpTransport>()](const QUrl& serverUrl) {
        return std::make_unique<ServerClient>(serverUrl, transport);
    };
}

}  // namespace photobook::server_client
