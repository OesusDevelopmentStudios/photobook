/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "app_manager/VideoPreviewImageProvider.hpp"

namespace photobook::app_manager
{

VideoPreviewImageProvider::VideoPreviewImageProvider(const video_player::VideoPlayer* player)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_player(player)
{}

// The id is the sprite's version, which only makes QML load it again; the sprite is always the one of now.
QImage VideoPreviewImageProvider::requestImage(const QString& /*id*/, QSize* size, const QSize& /*requestedSize*/)
{
    const QImage sprite = m_player->previewSpriteImage();
    if (size != nullptr)
    {
        *size = sprite.size();
    }

    return sprite;
}

}  // namespace photobook::app_manager
