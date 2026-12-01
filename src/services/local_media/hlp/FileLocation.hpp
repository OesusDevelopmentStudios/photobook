/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QString>

namespace photobook::local_media
{

// Where a file lies, as far as the trash cares.
struct FileLocation
{
    // KIO's trash would use the home trash for it: in the sandbox the app's own, which Dolphin never shows.
    bool onHomeDevice = true;
    // Reached through the document portal, which lets the app open the file but not move it to the trash.
    bool inDocumentPortal = false;
};

FileLocation locateFile(const QString& filePath);

}  // namespace photobook::local_media
