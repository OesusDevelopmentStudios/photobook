/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>
#include <optional>

#include <QImage>
#include <QList>
#include <QObject>
#include <QPoint>
#include <QSize>
#include <QString>

#include "FrameGrabber.hpp"

namespace photobook::video_preview
{

// Frames to show above the scrub bar of a local video, made by the app as the server makes a storyboard for a library
// video: up to 100, at fixed times. They are made in the background in an order that covers the bar evenly early (the
// middle, then the quarters, the eighths…), so coarse previews show at once and get finer. The frames of the video
// on screen and of the previous one are kept, so stepping back and forth does not start over.
class VideoPreview : public QObject
{
    Q_OBJECT

public:
    explicit VideoPreview(std::unique_ptr<FrameGrabber> grabber, QObject* parent = nullptr);
    ~VideoPreview() override;

    // Goes on with the frames still missing; stops the work for the video before.
    void open(const QString& filePath);
    // Stops the work, e.g. while a photo is on screen; the frames are kept.
    void close();

    QString filePath() const;  // the video opened last; empty if none
    int frameCount() const;    // the frames there will be; 0 until the video's length is known
    qint64 intervalMs() const;
    int madeCount() const;    // the frames made so far
    QSize frameSize() const;  // known once a frame is made
    // The frame made so far nearest to that time; a null image if none
    QImage frameNear(qint64 positionMs) const;
    int frameIndexNear(qint64 positionMs) const;  // -1 if none is made
    // The frames made so far in one image, row by row as the server's storyboard sprite; frames not made yet are left
    // transparent.
    QImage sprite() const;
    QPoint frameOffset(int index) const;  // where frame index begins in the sprite

Q_SIGNALS:
    void framesChanged();  // a frame was made, or another video opened

private:
    struct Frames
    {
        QString filePath;
        bool lengthKnown = false;
        qint64 intervalMs = 0;
        QSize frameSize;
        QList<QImage> images;  // null while not made
        QList<int> order;      // which frames to make, in turn
        qsizetype nextInOrder = 0;
    };

    void startWork();
    void lengthKnown(qint64 durationMs);
    void grabNext();
    void frameGrabbed(const QImage& frame);
    void stopWork();

    std::unique_ptr<FrameGrabber> m_grabber;
    std::optional<Frames> m_current;
    std::optional<Frames> m_previous;
    int m_waitingFor = -1;  // the frame being made; -1 while none is
    bool m_working = false;
};

}  // namespace photobook::video_preview
