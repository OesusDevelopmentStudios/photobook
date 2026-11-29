/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "VideoPreview.hpp"

#include <algorithm>
#include <cmath>

#include <QPainter>

#include "hlp/PreviewLayout.hpp"

namespace
{

constexpr int spriteColumns = 10;  // as the server's

}  // namespace

namespace photobook::video_preview
{

VideoPreview::VideoPreview(std::unique_ptr<FrameGrabber> grabber, QObject* parent)
    : QObject(parent)
    , m_grabber(std::move(grabber))
{
    connect(m_grabber.get(), &FrameGrabber::opened, this, &VideoPreview::lengthKnown);
    connect(m_grabber.get(), &FrameGrabber::grabbed, this, [this](qint64 /*positionMs*/, const QImage& frame) {
        frameGrabbed(frame);
    });
    connect(m_grabber.get(), &FrameGrabber::failed, this, &VideoPreview::stopWork);
}

VideoPreview::~VideoPreview() = default;

void VideoPreview::open(const QString& filePath)
{
    if (m_current.has_value() && m_current->filePath == filePath)
    {
        if (!m_working)
        {
            startWork();
        }

        return;
    }

    stopWork();
    if (m_previous.has_value() && m_previous->filePath == filePath)
    {
        std::swap(m_current, m_previous);
    }
    else
    {
        m_previous = std::move(m_current);
        m_current = Frames{};
        m_current->filePath = filePath;
    }

    Q_EMIT framesChanged();
    startWork();
}

void VideoPreview::close()
{
    stopWork();
}

QString VideoPreview::filePath() const
{
    return m_current.has_value() ? m_current->filePath : QString();
}

int VideoPreview::frameCount() const
{
    return m_current.has_value() ? static_cast<int>(m_current->images.size()) : 0;
}

qint64 VideoPreview::intervalMs() const
{
    return m_current.has_value() ? m_current->intervalMs : 0;
}

int VideoPreview::madeCount() const
{
    if (!m_current.has_value())
    {
        return 0;
    }

    return static_cast<int>(
        std::ranges::count_if(m_current->images, [](const QImage& image) { return !image.isNull(); }));
}

QSize VideoPreview::frameSize() const
{
    return m_current.has_value() ? m_current->frameSize : QSize();
}

QImage VideoPreview::frameNear(qint64 positionMs) const
{
    const int index = frameIndexNear(positionMs);
    return index < 0 ? QImage() : m_current->images.at(index);
}

int VideoPreview::frameIndexNear(qint64 positionMs) const
{
    if (!m_current.has_value() || m_current->images.isEmpty())
    {
        return -1;
    }

    const QList<QImage>& images = m_current->images;
    const auto last = static_cast<int>(images.size()) - 1;
    const int wanted = std::clamp(
        static_cast<int>(std::lround(static_cast<double>(positionMs) / static_cast<double>(m_current->intervalMs))),
        0,
        last);
    for (int distance = 0; distance <= last; ++distance)
    {
        for (const int index : {wanted - distance, wanted + distance})
        {
            if (index >= 0 && index <= last && !images.at(index).isNull())
            {
                return index;
            }
        }
    }

    return -1;
}

QImage VideoPreview::sprite() const
{
    if (!m_current.has_value() || m_current->frameSize.isEmpty())
    {
        return {};
    }

    const auto count = static_cast<int>(m_current->images.size());
    const int columns = std::min(spriteColumns, count);
    const int rows = (count + columns - 1) / columns;
    QImage sprite(columns * m_current->frameSize.width(), rows * m_current->frameSize.height(), QImage::Format_ARGB32);
    sprite.fill(Qt::transparent);
    QPainter painter(&sprite);
    for (int index = 0; index < count; ++index)
    {
        if (!m_current->images.at(index).isNull())
        {
            painter.drawImage(frameOffset(index), m_current->images.at(index));
        }
    }

    return sprite;
}

QPoint VideoPreview::frameOffset(int index) const
{
    if (!m_current.has_value() || index < 0)
    {
        return {};
    }

    const int columns = std::min(spriteColumns, static_cast<int>(m_current->images.size()));
    return {index % columns * m_current->frameSize.width(), index / columns * m_current->frameSize.height()};
}

// The grabber opens the file every time: it keeps nothing open while the work is stopped.
void VideoPreview::startWork()
{
    const bool complete = m_current->lengthKnown && m_current->nextInOrder >= m_current->order.size();
    if (complete)
    {
        return;
    }

    m_working = true;
    m_grabber->open(m_current->filePath);
}

void VideoPreview::lengthKnown(qint64 durationMs)
{
    if (!m_working)
    {
        return;
    }

    if (!m_current->lengthKnown)
    {
        const PreviewLayout layout = previewLayout(durationMs);
        m_current->lengthKnown = true;
        m_current->intervalMs = layout.intervalMs;
        m_current->images.resize(layout.frameCount);
        m_current->order = fillOrder(layout.frameCount);
    }

    grabNext();
}

void VideoPreview::grabNext()
{
    if (m_current->nextInOrder >= m_current->order.size())
    {
        stopWork();  // all made; the second player lets go of the file
        return;
    }

    m_waitingFor = m_current->order.at(m_current->nextInOrder++);
    m_grabber->grab(m_waitingFor * m_current->intervalMs);
}

// A frame that did not come is left out; the nearest one shows instead.
void VideoPreview::frameGrabbed(const QImage& frame)
{
    if (!m_working || m_waitingFor < 0)
    {
        return;
    }

    if (!frame.isNull())
    {
        if (m_current->frameSize.isEmpty())
        {
            m_current->frameSize = previewFrameSize(frame.size());
        }

        m_current->images[m_waitingFor] =
            frame.scaled(m_current->frameSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        Q_EMIT framesChanged();
    }

    m_waitingFor = -1;
    grabNext();
}

void VideoPreview::stopWork()
{
    if (!m_working)
    {
        return;
    }

    if (m_waitingFor >= 0)
    {
        --m_current->nextInOrder;  // asked for again next time
    }

    m_working = false;
    m_waitingFor = -1;
    m_grabber->close();
}

}  // namespace photobook::video_preview
