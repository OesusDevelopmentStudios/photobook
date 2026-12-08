/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "ViewTransform.hpp"

#include <algorithm>
#include <cmath>

namespace
{

constexpr int fullTurn = 360;
constexpr int quarterTurn = 90;

}  // namespace

namespace photobook::viewer
{

ViewTransform::ViewTransform(QObject* parent)
    : QObject(parent)
{}

ViewTransform::~ViewTransform() = default;

void ViewTransform::showMedia(QSize mediaSize, FitMode fitMode)
{
    m_mediaSize = mediaSize;
    m_fitMode = fitMode;
    m_fitToWindow = true;
    m_userScale = 1.0;
    m_rotationAngle = 0;
    Q_EMIT transformChanged();
}

void ViewTransform::setViewportSize(QSizeF viewportSize)
{
    if (viewportSize == m_viewportSize)
    {
        return;
    }

    m_viewportSize = viewportSize;
    followFitModeIfNotLarger();
    Q_EMIT transformChanged();
}

void ViewTransform::setFitMode(FitMode fitMode)
{
    if (fitMode == m_fitMode && m_fitToWindow)
    {
        return;
    }

    m_fitMode = fitMode;
    m_fitToWindow = true;
    Q_EMIT transformChanged();
}

void ViewTransform::setFitToWindow(bool fitToWindow)
{
    if (!fitToWindow)
    {
        showActualSize();
        return;
    }

    if (!m_fitToWindow)
    {
        m_fitToWindow = true;
        Q_EMIT transformChanged();
    }
}

void ViewTransform::zoomIn()
{
    zoomBySteps(1);
}

void ViewTransform::zoomOut()
{
    zoomBySteps(-1);
}

void ViewTransform::zoomBySteps(qreal steps)
{
    zoomBy(std::pow(zoomStep, steps));
}

void ViewTransform::zoomBy(qreal factor)
{
    const bool validFactor = std::isfinite(factor) && factor > 0;
    if (!hasMedia() || !validFactor)
    {
        return;
    }

    setUserScale(scale() * factor);
}

void ViewTransform::showActualSize()
{
    if (!hasMedia())
    {
        return;
    }

    setUserScale(1.0);
}

void ViewTransform::rotateClockwise()
{
    m_rotationAngle = (m_rotationAngle + quarterTurn) % fullTurn;
    followFitModeIfNotLarger();
    Q_EMIT transformChanged();
}

void ViewTransform::rotateCounterclockwise()
{
    m_rotationAngle = (m_rotationAngle + fullTurn - quarterTurn) % fullTurn;
    followFitModeIfNotLarger();
    Q_EMIT transformChanged();
}

QSize ViewTransform::mediaSize() const
{
    return m_mediaSize;
}

QSizeF ViewTransform::viewportSize() const
{
    return m_viewportSize;
}

ViewTransform::FitMode ViewTransform::fitMode() const
{
    return m_fitMode;
}

bool ViewTransform::fitToWindow() const
{
    return m_fitToWindow;
}

qreal ViewTransform::scale() const
{
    return m_fitToWindow ? fitScale() : m_userScale;
}

int ViewTransform::rotationAngle() const
{
    return m_rotationAngle;
}

QSizeF ViewTransform::displayedSize() const
{
    return rotatedMediaSize() * scale();
}

bool ViewTransform::canZoomIn() const
{
    return hasMedia() && scale() < maximumScale;
}

bool ViewTransform::canZoomOut() const
{
    return hasMedia() && !m_fitToWindow;
}

bool ViewTransform::hasMedia() const
{
    return !m_mediaSize.isEmpty();
}

QSizeF ViewTransform::rotatedMediaSize() const
{
    const bool sidesSwapped = m_rotationAngle == quarterTurn || m_rotationAngle == 3 * quarterTurn;
    return sidesSwapped ? QSizeF(m_mediaSize.transposed()) : QSizeF(m_mediaSize);
}

qreal ViewTransform::fitScale() const
{
    if (!hasMedia() || m_viewportSize.isEmpty())
    {
        return 1.0;
    }

    const QSizeF mediaSize = rotatedMediaSize();
    const qreal widthScale = m_viewportSize.width() / mediaSize.width();
    const qreal heightScale = m_viewportSize.height() / mediaSize.height();
    switch (m_fitMode)
    {
    case FitMode::ShrinkToFit:
        return std::min({1.0, widthScale, heightScale});
    case FitMode::Fit:
        return std::min(widthScale, heightScale);
    case FitMode::Fill:
        return std::max(widthScale, heightScale);
    case FitMode::ActualSize:
        return 1.0;
    }

    return 1.0;
}

void ViewTransform::setUserScale(qreal scale)
{
    m_userScale = std::min(scale, maximumScale);
    m_fitToWindow = false;
    followFitModeIfNotLarger();
    Q_EMIT transformChanged();
}

void ViewTransform::followFitModeIfNotLarger()
{
    if (!m_fitToWindow && m_userScale <= fitScale())
    {
        m_fitToWindow = true;
    }
}

}  // namespace photobook::viewer
