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

// name in folder, or "name (2).ext", "name (3).ext"…: the first that neither a file nor a download (".part") has.
QString freeFilePath(const QString& folder, const QString& name);

}  // namespace photobook::server_client
