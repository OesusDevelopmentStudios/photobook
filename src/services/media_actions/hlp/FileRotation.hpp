/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <expected>

#include <QString>

namespace photobook::media_actions
{

enum class RotationSaving
{
    OrientationTag,  // only the EXIF orientation changes: JPEG and TIFF, whose tag Qt applies when showing them
    Pixels,          // PNG and BMP, without that tag: the pixels are turned and saved again
    NotPossible,     // e.g. WebP (Qt ignores its tag, and it is usually lossy) or an animated GIF
};

RotationSaving rotationSavingFor(const QString& mimeType);

// Whether saveRotation() loses nothing of the file: not an animation, for example. Reads a PNG or BMP.
bool canSaveRotation(const QString& filePath, const QString& mimeType);

// Turns the image in the file clockwise by 90, 180 or 270 degrees from how it is shown now. The reason if
// it could not.
std::expected<void, QString> saveRotation(const QString& filePath, const QString& mimeType, int clockwiseDegrees);

}  // namespace photobook::media_actions
