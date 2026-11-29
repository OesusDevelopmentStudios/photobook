/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QQuickImageProvider>

#include "VideoPlayer.hpp"

namespace photobook::app_manager
{

// The preview sprite of the local video on screen, for QML's Image. Asked for on the GUI thread (the Image loads it
// synchronously), as the frames are made there.
class VideoPreviewImageProvider : public QQuickImageProvider
{
public:
    explicit VideoPreviewImageProvider(
        const video_player::VideoPlayer* player);  // not owned; must outlive the provider

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

private:
    const video_player::VideoPlayer* m_player;
};

}  // namespace photobook::app_manager
