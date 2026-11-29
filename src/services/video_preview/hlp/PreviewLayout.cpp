/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "hlp/PreviewLayout.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{

constexpr int maximumFrames = 100;
constexpr qint64 minimumIntervalMs = 1000;
constexpr int frameWidth = 160;
constexpr int maximumFrameHeight = 320;

qint64 divideRoundingUp(qint64 dividend, qint64 divisor)
{
    return (dividend + divisor - 1) / divisor;
}

}  // namespace

namespace photobook::video_preview
{

PreviewLayout previewLayout(qint64 durationMs)
{
    if (durationMs <= 0)
    {
        return {};
    }

    const qint64 intervalMs = std::max(minimumIntervalMs, divideRoundingUp(durationMs, maximumFrames));
    const auto frameCount =
        static_cast<int>(std::clamp<qint64>(divideRoundingUp(durationMs, intervalMs), 1, maximumFrames));
    return PreviewLayout{intervalMs, frameCount};
}

QSize previewFrameSize(QSize videoFrameSize)
{
    if (videoFrameSize.isEmpty())
    {
        return {};
    }

    int width = std::min(frameWidth, videoFrameSize.width());  // a small video is not made larger
    int height =
        std::max(1, static_cast<int>(std::lround(double(width) * videoFrameSize.height() / videoFrameSize.width())));
    if (height > maximumFrameHeight)
    {
        width = std::max(1, static_cast<int>(std::lround(double(width) * maximumFrameHeight / height)));
        height = maximumFrameHeight;
    }

    return {width, height};
}

QList<int> fillOrder(int frameCount)
{
    // Breadth first through the halves: [first, end) ranges still without a frame
    QList<int> order;
    QList<std::pair<int, int>> ranges{{0, std::max(0, frameCount)}};
    for (qsizetype next = 0; next < ranges.size(); ++next)
    {
        const auto [first, end] = ranges.at(next);
        if (first >= end)
        {
            continue;
        }

        const int middle = (first + end) / 2;
        order.append(middle);
        ranges.append({first, middle});
        ranges.append({middle + 1, end});
    }

    return order;
}

}  // namespace photobook::video_preview
