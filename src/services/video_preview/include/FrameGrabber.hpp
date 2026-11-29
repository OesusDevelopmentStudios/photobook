/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QImage>
#include <QObject>
#include <QString>

namespace photobook::video_preview
{

// Takes single frames out of a video file, one at a time. Once open() or close() is called, nothing more comes for the
// video before.
class FrameGrabber : public QObject
{
    Q_OBJECT

public:
    ~FrameGrabber() override;

    virtual void open(const QString& filePath) = 0;  // opened() or failed() follows
    virtual void close() = 0;
    virtual void grab(qint64 positionMs) = 0;  // after opened(); grabbed() follows

Q_SIGNALS:
    void opened(qint64 durationMs);
    // As the video shows it then, turned as the file says; a null image if none came
    void grabbed(qint64 positionMs, const QImage& frame);
    void failed();  // the file cannot be played
};

}  // namespace photobook::video_preview
