/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QString>

namespace photobook::updates
{

// Whether `latest` (a release tag such as "v0.3.1") is a newer version than `current` (the app's, such as "0.3.0").
// A version with anything after MAJOR.MINOR.PATCH, such as a build between releases, comes before that release.
// False if either is no version.
bool isNewerVersion(const QString& latest, const QString& current);

// "v0.3.1" → "0.3.1", as shown
QString shownVersion(const QString& tag);

}  // namespace photobook::updates
