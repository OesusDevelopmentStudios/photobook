/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QString>

namespace photobook::library
{

// The user's search, then the tab's filter: terms of their own, so that an error's position stays in the user's text
inline QString withTabQuery(const QString& search, const QString& tabQuery)
{
    return search.isEmpty() ? tabQuery : tabQuery.isEmpty() ? search : search + QLatin1Char(' ') + tabQuery;
}

}  // namespace photobook::library
