/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QString>

#include "ApiTypes.hpp"

namespace photobook::server_client
{

// The name the server gave the file when it was uploaded, without any folders; a made-up one if it has none.
QString downloadName(const Media& media);

}  // namespace photobook::server_client
