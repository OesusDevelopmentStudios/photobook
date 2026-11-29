/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include "MediaLoader.hpp"

namespace photobook::local_media
{

class QtMediaLoader : public MediaLoader
{
public:
    std::expected<MediaInfo, MediaLoadError> loadInfo(const QString& filePath) const override;
    QDateTime readCaptureDate(const QString& filePath) const override;
};

}  // namespace photobook::local_media
