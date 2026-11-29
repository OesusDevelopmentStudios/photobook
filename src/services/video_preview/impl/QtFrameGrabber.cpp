/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "impl/QtFrameGrabber.hpp"

#include <chrono>
#include <cstdlib>

#include <QUrl>
#include <QVideoFrame>

namespace
{

// Seeks measured 2–105 ms on phone videos; a frame that takes this long is not coming.
constexpr std::chrono::seconds frameTimeout{3};
// A frame further from the time asked for is another one: pausing shows the first frame, which may arrive after the
// first seek was asked for. Frames are at least a second apart.
constexpr qint64 toleranceMs = 500;

}  // namespace

namespace photobook::video_preview
{

QtFrameGrabber::QtFrameGrabber()
{
    m_player.setVideoSink(&m_sink);  // and no audio output: silent
    m_frameTimeout.setSingleShot(true);
    m_frameTimeout.setInterval(frameTimeout);
    // Queued: the player must not be changed from inside its own signals. Clearing its source while it reported, from
    // inside pause(), that it has no decoder for the video crashed Qt's FFmpeg plugin. The handlers read the player's
    // state as it is by then, so a signal about a video closed meanwhile does nothing.
    connect(&m_player, &QMediaPlayer::mediaStatusChanged, this, &QtFrameGrabber::statusChanged, Qt::QueuedConnection);
    connect(&m_player, &QMediaPlayer::errorOccurred, this, &QtFrameGrabber::errorOccurred, Qt::QueuedConnection);
    connect(&m_sink, &QVideoSink::videoFrameChanged, this, &QtFrameGrabber::frameArrived, Qt::QueuedConnection);
    connect(&m_frameTimeout, &QTimer::timeout, this, &QtFrameGrabber::giveUp);
}

QtFrameGrabber::~QtFrameGrabber() = default;

void QtFrameGrabber::open(const QString& filePath)
{
    close();
    m_opening = true;
    m_player.setSource(QUrl::fromLocalFile(filePath));
}

void QtFrameGrabber::close()
{
    m_opening = false;
    m_wantedMs.reset();
    m_frameTimeout.stop();
    m_player.setSource({});  // lets go of the file and the decoder
}

void QtFrameGrabber::grab(qint64 positionMs)
{
    m_wantedMs = positionMs;
    m_frameTimeout.start();
    m_player.setPosition(positionMs);
}

// A stopped player shows nothing when it seeks; a paused one shows the frame at each new position.
void QtFrameGrabber::statusChanged()
{
    if (!m_opening)
    {
        return;
    }

    const QMediaPlayer::MediaStatus status = m_player.mediaStatus();
    if (status == QMediaPlayer::LoadedMedia)
    {
        m_opening = false;
        m_player.pause();
        Q_EMIT opened(m_player.duration());
    }
    else if (status == QMediaPlayer::InvalidMedia)
    {
        close();
        Q_EMIT failed();
    }
}

// E.g. no decoder for the video
void QtFrameGrabber::errorOccurred()
{
    if (m_player.error() != QMediaPlayer::NoError && !m_player.source().isEmpty())
    {
        close();
        Q_EMIT failed();
    }
}

void QtFrameGrabber::frameArrived(const QVideoFrame& frame)
{
    if (!m_wantedMs.has_value() || !frame.isValid() || std::abs(frame.startTime() / 1000 - *m_wantedMs) > toleranceMs)
    {
        return;
    }

    const qint64 positionMs = *m_wantedMs;
    m_wantedMs.reset();
    m_frameTimeout.stop();
    Q_EMIT grabbed(positionMs, frame.toImage());
}

void QtFrameGrabber::giveUp()
{
    if (m_wantedMs.has_value())
    {
        const qint64 positionMs = *m_wantedMs;
        m_wantedMs.reset();
        Q_EMIT grabbed(positionMs, QImage());
    }
}

}  // namespace photobook::video_preview
