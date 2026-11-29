/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "VideoPlayerFactory.hpp"

#include "impl/QtFrameGrabber.hpp"

namespace photobook::video_player
{

std::unique_ptr<VideoPlayer> createVideoPlayer(connection::Connection* connection, settings::Settings* settings)
{
    return std::make_unique<VideoPlayer>(connection, settings, createVideoPreview());
}

std::unique_ptr<VideoPreview> createVideoPreview()
{
    return std::make_unique<VideoPreview>(std::make_unique<QtFrameGrabber>());
}

}  // namespace photobook::video_player
