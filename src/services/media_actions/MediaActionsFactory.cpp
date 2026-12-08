/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "MediaActionsFactory.hpp"

#include "LocalMediaFactory.hpp"
#include "impl/KioFileManager.hpp"

namespace photobook::media_actions
{

std::unique_ptr<MediaActions> createMediaActions(connection::Connection* connection)
{
    return std::make_unique<MediaActions>(connection, std::make_unique<KioFileManager>(), local_media::createTrash());
}

}  // namespace photobook::media_actions
