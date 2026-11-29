/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QList>
#include <QSize>
#include <QtTypes>

namespace photobook::video_preview
{

// When the frames of a video's previews show it, as the library server lays out a storyboard: frame i at
// i * intervalMs, up to 100 frames, at least a second apart.
struct PreviewLayout
{
    qint64 intervalMs = 0;
    int frameCount = 0;
};

PreviewLayout previewLayout(qint64 durationMs);

// A frame's size for a video frame of that size: 160 pixels wide, or the video's width if it is narrower; a very tall
// video's frames at most 320 high, as the server makes them.
QSize previewFrameSize(QSize videoFrameSize);

// The order to make frames in, so that they cover the bar evenly early: the middle, then the middle of each half, of
// each quarter… Every frame of 0 to frameCount - 1 once.
QList<int> fillOrder(int frameCount);

}  // namespace photobook::video_preview
