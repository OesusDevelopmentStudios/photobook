/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "ImageLoader.hpp"

#include <algorithm>
#include <array>

#include <KLocalizedString>

namespace photobook::image_loader
{

// Defined here rather than in the header, so the class's virtual table is created in one place only.
ImageLoader::~ImageLoader() = default;

QString describeError(ImageLoadError error)
{
    switch (error)
    {
    case ImageLoadError::FileNotFound:
        return i18nc("@info", "The file does not exist.");
    case ImageLoadError::NotAFile:
        return i18nc("@info", "This is not a file.");
    case ImageLoadError::PermissionDenied:
        return i18nc("@info", "You do not have permission to read this file.");
    case ImageLoadError::UnsupportedFormat:
        return i18nc("@info", "This file is not an image or video in a supported format.");
    case ImageLoadError::InvalidImageData:
        return i18nc("@info", "The image file is damaged.");
    }

    return {};
}

bool isVideoType(const QMimeType& mimeType)
{
    // M4V files are video/mp4 (video/x-m4v is an alias of it).
    static constexpr std::array videoTypes{
        QLatin1StringView("video/mp4"),
        QLatin1StringView("video/quicktime"),
        QLatin1StringView("video/webm"),
        QLatin1StringView("video/x-matroska"),
        QLatin1StringView("video/x-msvideo"),
    };
    const auto isVideoTypeName = [](const QString& name) { return std::ranges::contains(videoTypes, name); };
    return isVideoTypeName(mimeType.name()) || std::ranges::any_of(mimeType.aliases(), isVideoTypeName);
}

}  // namespace photobook::image_loader
