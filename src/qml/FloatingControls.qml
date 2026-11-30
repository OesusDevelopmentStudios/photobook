// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami

// Controls floating over the media, at the bottom and at the top: shown together when the pointer moves, hidden again
// after hideDelay; the pointer is hidden with them. Only watches the mouse, so the media below still gets all input.
Item {
    id: overlay

    property Component controls: null     // at the bottom
    property Component topControls: null
    property bool held: false  // shown anyway, e.g. while paused or while a menu of the controls is open
    property int hideDelay: 3000
    readonly property Item controlsItem: loader.item as Item
    readonly property Item topControlsItem: topLoader.item as Item
    readonly property bool shown: visible && (moved || held || controlsHover.hovered || topControlsHover.hovered)
    property bool moved: false  // the pointer moved within hideDelay

    function reveal() {
        moved = true;
        hideTimer.restart();
    }

    // Shown at first: whoever opened the overlay has the pointer on the screen.
    onVisibleChanged: {
        if (visible) {
            reveal();
        } else {
            moved = false;
        }
    }

    // Qt also reports the pointer when the scene under it changes, e.g. while the controls fade: only a move counts.
    HoverHandler {
        property point lastPosition: Qt.point(-1, -1)

        cursorShape: overlay.shown ? Qt.ArrowCursor : Qt.BlankCursor
        onPointChanged: {
            if (point.position !== lastPosition) {
                lastPosition = point.position;
                overlay.reveal();
            }
        }
    }

    Timer {
        id: hideTimer

        interval: overlay.hideDelay
        onTriggered: overlay.moved = false
    }

    Loader {
        id: loader

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Kirigami.Units.gridUnit
        width: Math.min(parent.width - Kirigami.Units.gridUnit * 2, Kirigami.Units.gridUnit * 50)
        sourceComponent: overlay.controls
        opacity: overlay.shown ? 1 : 0
        visible: opacity > 0

        Behavior on opacity {
            NumberAnimation {
                duration: Kirigami.Units.longDuration
            }
        }

        HoverHandler {
            id: controlsHover
        }
    }

    Loader {
        id: topLoader

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: Kirigami.Units.gridUnit
        width: Math.min(implicitWidth, parent.width - Kirigami.Units.gridUnit * 2)
        sourceComponent: overlay.topControls
        opacity: loader.opacity
        visible: opacity > 0

        HoverHandler {
            id: topControlsHover
        }
    }
}
