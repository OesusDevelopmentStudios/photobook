/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <functional>
#include <memory>

#include <QUrl>

#include "ServerClient.hpp"

namespace photobook::server_client
{

// A client with a network of its own, for one used alone: its requests end with it.
std::unique_ptr<ServerClient> createServerClient(const QUrl& serverUrl);

using ServerClientFactory = std::function<std::unique_ptr<ServerClient>(const QUrl& serverUrl)>;

// Clients sharing one network, which lives as long as the factory or a client does: a request still ends, with its
// answer, when its client is replaced meanwhile.
ServerClientFactory createServerClientFactory();

}  // namespace photobook::server_client
