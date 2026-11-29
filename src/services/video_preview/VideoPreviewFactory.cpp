/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "VideoPreviewFactory.hpp"

#include "impl/QtFrameGrabber.hpp"

namespace photobook::video_preview
{

std::unique_ptr<VideoPreview> createVideoPreview()
{
    return std::make_unique<VideoPreview>(std::make_unique<QtFrameGrabber>());
}

}  // namespace photobook::video_preview
