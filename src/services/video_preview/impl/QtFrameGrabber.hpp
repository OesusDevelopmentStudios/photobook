/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QMediaPlayer>
#include <QTimer>
#include <QVideoSink>

#include "FrameGrabber.hpp"

namespace photobook::video_preview
{

// A second player, silent and paused: each seek shows one frame, which its video sink receives.
class QtFrameGrabber : public FrameGrabber
{
    Q_OBJECT

public:
    QtFrameGrabber();
    ~QtFrameGrabber() override;

    void open(const QString& filePath) override;
    void close() override;
    void grab(qint64 positionMs) override;

private:
    void statusChanged();
    void errorOccurred();
    void frameArrived(const QVideoFrame& frame);
    void giveUp();

    // The sink before the player: the player uses it until it is destroyed, so the sink must outlive it.
    QVideoSink m_sink;
    QMediaPlayer m_player;
    QTimer m_frameTimeout;
    bool m_opening = false;
    std::optional<qint64> m_wantedMs;
};

}  // namespace photobook::video_preview
