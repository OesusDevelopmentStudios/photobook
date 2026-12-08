/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include "FolderScanner.hpp"
#include "MediaLoader.hpp"
#include "Trash.hpp"

namespace photobook::local_media
{

std::unique_ptr<MediaLoader> createMediaLoader();

// The media loader provides the capture dates for SortOrder::Date.
std::unique_ptr<FolderScanner> createFolderScanner(std::unique_ptr<const MediaLoader> mediaLoader);

// The desktop's trash: through KIO, or in a Flatpak through the Trash portal (KIO for other drives).
std::unique_ptr<Trash> createTrash();

}  // namespace photobook::local_media
