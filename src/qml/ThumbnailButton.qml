// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

// A small button on a thumbnail, its text as the tooltip. White on dark, so it reads over any picture, and drawn here:
// some icon themes have only one star for both, or coloured ones.
Controls.AbstractButton {
    id: button

    enum Shape {
        Minus,
        EmptyStar,
        FullStar
    }

    required property int shape

    implicitWidth: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing * 2
    implicitHeight: implicitWidth

    Controls.ToolTip.text: text
    Controls.ToolTip.visible: hovered
    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay

    background: Rectangle {
        radius: height / 2
        color: Qt.rgba(0, 0, 0, button.hovered ? 0.85 : 0.6)
        border.width: button.visualFocus ? 1 : 0
        border.color: Kirigami.Theme.focusColor
    }

    contentItem: Item {
        // Drawn on a field of 16 × 16
        Shape {
            anchors.centerIn: parent
            width: 16
            height: 16
            scale: Kirigami.Units.iconSizes.small / 16
            opacity: button.enabled ? 1 : 0.5
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeColor: "white"
                strokeWidth: button.shape === ThumbnailButton.Shape.Minus ? 2 : 1.2
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                fillColor: button.shape === ThumbnailButton.Shape.FullStar ? "white" : "transparent"

                PathSvg {
                    path: button.shape === ThumbnailButton.Shape.Minus
                          ? "M 4 8 L 12 8"
                          : "M 8 1.8 L 9.8 5.9 L 14.2 6.3 L 10.9 9.2 L 11.9 13.6 L 8 11.3 L 4.1 13.6 L 5.1 9.2 L 1.8 6.3 "
                            + "L 6.2 5.9 Z"
                }
            }
        }
    }
}
