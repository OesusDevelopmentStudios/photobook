/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QDateTime>
#include <QString>

namespace photobook::local_media
{

struct ExifInfo
{
    // DateTimeOriginal, else DateTimeDigitized; invalid if neither can be read. EXIF dates carry no time zone: read as
    // local time.
    QDateTime captureDate;
    // Empty where the file does not say
    QString cameraMake;
    QString cameraModel;
    QString software;
};

// Thread-safe
ExifInfo readExifInfo(const QString& filePath);

// What a file says about its making, as the library server tidies it: on one line, not endlessly long, and without the
// spaces cameras fill their fields up with
QString tidiedText(const QString& text);

}  // namespace photobook::local_media
