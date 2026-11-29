/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "LocalMediaFactory.hpp"

#include "impl/QtFolderScanner.hpp"
#include "impl/QtMediaLoader.hpp"

namespace photobook::local_media
{

std::unique_ptr<MediaLoader> createMediaLoader()
{
    return std::make_unique<QtMediaLoader>();
}

std::unique_ptr<FolderScanner> createFolderScanner(std::unique_ptr<const MediaLoader> mediaLoader)
{
    return std::make_unique<QtFolderScanner>(std::move(mediaLoader));
}

}  // namespace photobook::local_media
