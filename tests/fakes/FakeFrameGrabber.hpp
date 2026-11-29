/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QColor>
#include <QImage>
#include <QList>
#include <QStringList>

#include "FrameGrabber.hpp"

namespace photobook::fakes
{

// Answers only when the test says so; remembers what it was asked.
class FakeFrameGrabber : public video_preview::FrameGrabber
{
public:
    void open(const QString& filePath) override
    {
        openedFiles.append(filePath);
        isOpen = true;
        wanted.reset();
    }

    void close() override
    {
        isOpen = false;
        wanted.reset();
    }

    void grab(qint64 positionMs) override
    {
        grabbedTimes.append(positionMs);
        wanted = positionMs;
    }

    void answerOpened(qint64 durationMs)
    {
        Q_EMIT opened(durationMs);
    }

    // A frame of that colour, 1280 × 720 as a video shows it; a null one if not valid
    void answerFrame(const QColor& colour = Qt::darkCyan)
    {
        QImage frame;
        if (colour.isValid())
        {
            frame = QImage(1280, 720, QImage::Format_RGB32);
            frame.fill(colour);
        }

        const qint64 positionMs = wanted.value_or(-1);
        wanted.reset();
        Q_EMIT grabbed(positionMs, frame);
    }

    void answerFailed()
    {
        isOpen = false;
        Q_EMIT failed();
    }

    QStringList openedFiles;
    QList<qint64> grabbedTimes;
    std::optional<qint64> wanted;
    bool isOpen = false;
};

}  // namespace photobook::fakes
