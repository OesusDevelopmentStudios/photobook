/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QDateTime>
#include <QString>

namespace photobook::image_loader
{

// When a video was recorded, from the fields the library server reads through FFmpeg:
// - MP4 and QuickTime: Apple's creation date, the local time where it was recorded (in the movie's metadata or its user
//   data's); else the movie header's creation time, in UTC;
// - Matroska and WebM: the segment's date, in UTC.
// The local time comes as local time, like an EXIF date; UTC as UTC. Invalid for other files, without a date, or with
// one before 1971 (what some cameras write when they do not know it). Reads only a few small parts of the file.
// Thread-safe.
QDateTime readVideoRecordingTime(const QString& filePath);

}  // namespace photobook::image_loader
