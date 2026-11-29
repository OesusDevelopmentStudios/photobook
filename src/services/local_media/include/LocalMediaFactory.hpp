/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include "FolderScanner.hpp"
#include "MediaLoader.hpp"

namespace photobook::local_media
{

std::unique_ptr<MediaLoader> createMediaLoader();

// The image loader provides the capture dates for SortOrder::Date.
std::unique_ptr<FolderScanner> createFolderScanner(std::unique_ptr<const MediaLoader> mediaLoader);

}  // namespace photobook::local_media
