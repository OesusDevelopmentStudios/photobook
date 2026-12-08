/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QObject>
#include <QSize>
#include <QSizeF>

namespace photobook::viewer
{

// The zoom and rotation of the view; the file is never changed. The scale follows the fit mode until the user
// zooms. A scale the user chose is always larger than the fit mode's: zooming out further, or enlarging the window,
// switches back to the fit mode.
class ViewTransform : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QSize mediaSize READ mediaSize NOTIFY transformChanged)
    Q_PROPERTY(FitMode fitMode READ fitMode WRITE setFitMode NOTIFY transformChanged)
    Q_PROPERTY(QSizeF viewportSize READ viewportSize WRITE setViewportSize NOTIFY transformChanged)
    Q_PROPERTY(bool fitToWindow READ fitToWindow WRITE setFitToWindow NOTIFY transformChanged)
    Q_PROPERTY(qreal scale READ scale NOTIFY transformChanged)
    Q_PROPERTY(int rotationAngle READ rotationAngle NOTIFY transformChanged)
    Q_PROPERTY(QSizeF displayedSize READ displayedSize NOTIFY transformChanged)
    Q_PROPERTY(bool canZoomIn READ canZoomIn NOTIFY transformChanged)
    Q_PROPERTY(bool canZoomOut READ canZoomOut NOTIFY transformChanged)

public:
    enum class FitMode
    {
        ShrinkToFit,  // the whole item, never enlarged beyond 100 %: images
        Fit,          // the whole item, enlarged too
        Fill,         // the whole window, edges cut off
        ActualSize,   // 100 %
    };
    Q_ENUM(FitMode)

    static constexpr qreal maximumScale = 16.0;
    static constexpr qreal zoomStep = 1.25;

    explicit ViewTransform(QObject* parent = nullptr);
    ~ViewTransform() override;

    // Following the fit mode, not rotated. An empty size: nothing shown.
    void showMedia(QSize mediaSize, FitMode fitMode = FitMode::ShrinkToFit);

    void setViewportSize(QSizeF viewportSize);
    void setFitMode(FitMode fitMode);       // and follows it again
    void setFitToWindow(bool fitToWindow);  // true follows the fit mode again; false shows the actual size

    Q_INVOKABLE void zoomIn();
    Q_INVOKABLE void zoomOut();
    Q_INVOKABLE void zoomBySteps(qreal steps);  // one step per mouse wheel notch; negative zooms out
    Q_INVOKABLE void zoomBy(qreal factor);
    Q_INVOKABLE void showActualSize();
    Q_INVOKABLE void rotateClockwise();
    Q_INVOKABLE void rotateCounterclockwise();

    QSize mediaSize() const;  // before rotation, in pixels
    QSizeF viewportSize() const;
    FitMode fitMode() const;
    bool fitToWindow() const;  // whether the scale follows the fit mode
    qreal scale() const;
    int rotationAngle() const;     // clockwise: 0, 90, 180 or 270
    QSizeF displayedSize() const;  // the rotated, scaled item on screen
    bool canZoomIn() const;
    bool canZoomOut() const;

Q_SIGNALS:
    void transformChanged();

private:
    bool hasMedia() const;
    QSizeF rotatedMediaSize() const;
    qreal fitScale() const;
    void setUserScale(qreal scale);
    void followFitModeIfNotLarger();

    QSize m_mediaSize;
    QSizeF m_viewportSize;
    FitMode m_fitMode = FitMode::ShrinkToFit;
    bool m_fitToWindow = true;
    qreal m_userScale = 1.0;  // used when not fitting
    int m_rotationAngle = 0;
};

}  // namespace photobook::viewer
