/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "ImageActionsFactory.hpp"

#include "LocalMediaFactory.hpp"
#include "impl/KioFileManager.hpp"

namespace photobook::image_actions
{

std::unique_ptr<ImageActions> createImageActions(connection::Connection* connection)
{
    return std::make_unique<ImageActions>(connection, std::make_unique<KioFileManager>(), local_media::createTrash());
}

}  // namespace photobook::image_actions
