/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QString>

namespace photobook::utils
{

// name in folder, or "name (2).ext", "name (3).ext"…: the first that neither a file (a link, even a broken one) nor a
// file on its way (".part") has.
QString freeFilePath(const QString& folder, const QString& name);

}  // namespace photobook::utils
