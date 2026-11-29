/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "LocalMediaFactory.hpp"

#include "impl/QtFolderScanner.hpp"
#include "impl/QtImageLoader.hpp"

namespace photobook::local_media
{

std::unique_ptr<ImageLoader> createImageLoader()
{
    return std::make_unique<QtImageLoader>();
}

std::unique_ptr<FolderScanner> createFolderScanner(std::unique_ptr<const ImageLoader> imageLoader)
{
    return std::make_unique<QtFolderScanner>(std::move(imageLoader));
}

}  // namespace photobook::local_media
