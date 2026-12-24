// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami

// The line at a sidebar's right edge. Dragged, it makes the sidebar wider or narrower: the sidebar takes its width from
// here. A double-click gives it the width it had at first.
Kirigami.Separator {
    id: edge

    required property SidebarWidth sidebarWidth
    required property real availableWidth  // for the sidebar and what is beside it

    // The chosen width stays kept while a small window allows only less.
    readonly property real shownWidth: limited(draggedWidth >= 0 ? draggedWidth
                                                                 : sidebarWidth.width * Kirigami.Units.gridUnit)
    property real draggedWidth: -1  // while dragged; kept on release

    function limited(width: real): real {
        const minimum = sidebarWidth.minimum * Kirigami.Units.gridUnit;
        return Math.round(Math.max(minimum, Math.min(width, availableWidth * 0.4)));
    }

    z: 1  // the area to grab is over what is beside it

    MouseArea {
        id: grabArea

        property bool dragging: false
        property real pressedAt  // in the window: the edge moves along
        property real widthBefore

        function windowX(mouse: MouseEvent): real {
            return mapToItem(null, mouse.x, mouse.y).x;
        }

        function keepWidth() {
            if (edge.draggedWidth >= 0) {
                edge.sidebarWidth.width = edge.limited(edge.draggedWidth) / Kirigami.Units.gridUnit;
                edge.draggedWidth = -1;
            }
            dragging = false;
        }

        objectName: "sidebarEdge"
        anchors.fill: parent
        // More to the right: at the left is the sidebar's scroll bar.
        anchors.leftMargin: -Kirigami.Units.smallSpacing / 2
        anchors.rightMargin: -Kirigami.Units.largeSpacing
        cursorShape: Qt.SplitHCursor
        preventStealing: true

        onPressed: mouse => {
            pressedAt = windowX(mouse);
            widthBefore = edge.shownWidth;
            dragging = true;
        }
        onPositionChanged: mouse => {
            const moved = windowX(mouse) - pressedAt;
            if (dragging && (moved !== 0 || edge.draggedWidth >= 0)) {  // a click alone changes nothing
                edge.draggedWidth = Math.max(0, widthBefore + moved);
            }
        }
        onReleased: keepWidth()
        onCanceled: keepWidth()
        onDoubleClicked: {
            dragging = false;  // the second press drags no more
            edge.draggedWidth = -1;
            edge.sidebarWidth.reset();
        }
    }
}
