/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "FrameGrabber.hpp"

namespace photobook::video_preview
{

// Defined here rather than in the header, so the class's virtual table is created in one place only.
FrameGrabber::~FrameGrabber() = default;

}  // namespace photobook::video_preview
