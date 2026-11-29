/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "VideoPlayerFactory.hpp"

#include "VideoPreviewFactory.hpp"

namespace photobook::video_player
{

std::unique_ptr<VideoPlayer> createVideoPlayer(connection::Connection* connection, settings::Settings* settings)
{
    return std::make_unique<VideoPlayer>(connection, settings, video_preview::createVideoPreview());
}

}  // namespace photobook::video_player
