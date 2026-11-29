/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include "VideoPreview.hpp"

namespace photobook::video_preview
{

// Frames taken with a second, silent player of Qt Multimedia
std::unique_ptr<VideoPreview> createVideoPreview();

}  // namespace photobook::video_preview
