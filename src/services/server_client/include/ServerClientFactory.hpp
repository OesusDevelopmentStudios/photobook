/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include <QUrl>

#include "ServerClient.hpp"

namespace photobook::server_client
{

// A client for the server at serverUrl that sends its requests over the network
std::unique_ptr<ServerClient> createServerClient(const QUrl& serverUrl);

}  // namespace photobook::server_client
