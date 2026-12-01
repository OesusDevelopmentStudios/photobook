/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "LocalMediaFactory.hpp"

#include <KSandbox>

#include "impl/FlatpakTrash.hpp"
#include "impl/KioTrash.hpp"
#include "impl/PortalTrash.hpp"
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

std::unique_ptr<Trash> createTrash()
{
    if (KSandbox::isFlatpak())
    {
        return std::make_unique<FlatpakTrash>(std::make_unique<PortalTrash>(), std::make_shared<KioTrash>());
    }

    return std::make_unique<KioTrash>();
}

}  // namespace photobook::local_media
