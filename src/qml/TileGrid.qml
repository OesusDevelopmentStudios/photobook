// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// Square tiles of the size chosen in the sidebar, as many in a row as fit; Ctrl+wheel resizes them.
GridView {
    id: grid

    required property LibraryView libraryView
    // They fade out at the top and bottom while there is more to scroll to.
    property bool edgesFade: true

    readonly property real tileWidth: libraryView.tileSize * Kirigami.Units.gridUnit
    readonly property int columns: Math.max(1, Math.floor(width / tileWidth))
    readonly property real thumbnailSize: tileWidth - Kirigami.Units.smallSpacing * 2  // the tile's padding
    readonly property bool largeThumbnails:
        libraryView.needsLargeThumbnail(thumbnailSize * Screen.devicePixelRatio)

    // As TileRowsView's; null while it is out of sight
    function tileAt(row: int): Item {
        return itemAtIndex(row);
    }

    // Keeps the top tile in view: a new tile size reflows the grid, which would otherwise jump away.
    function resizeTiles(resize) {
        const topIndex = indexAt(cellWidth / 2, contentY + cellHeight / 2);
        resize();
        forceLayout();
        positionViewAtIndex(topIndex, GridView.Beginning);  // none for -1, no tile in view
    }

    anchors.leftMargin: Kirigami.Units.smallSpacing
    anchors.rightMargin: Kirigami.Units.smallSpacing
    // Flickable margins at the top and bottom, not anchors, so the gap scrolls with the tiles.
    topMargin: Kirigami.Units.smallSpacing
    bottomMargin: Kirigami.Units.smallSpacing
    clip: true
    cellWidth: width / columns
    cellHeight: cellWidth
    reuseItems: true

    Controls.ScrollBar.vertical: Controls.ScrollBar {
        id: scrollBar
    }

    // Accepts touchpads too: some mice report themselves as touchpads.
    WheelHandler {
        target: null
        acceptedModifiers: Qt.ControlModifier
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => grid.resizeTiles(
            () => grid.libraryView.resizeTilesBySteps(event.angleDelta.y / 120))  // 120: one notch
    }

    EdgeFade {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.rightMargin: scrollBar.width  // the scroll bar stays sharp
        visible: grid.edgesFade
        shown: !grid.atYBeginning
    }

    EdgeFade {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.rightMargin: scrollBar.width
        visible: grid.edgesFade
        shown: !grid.atYEnd
        rotation: 180  // opaque at the bottom
    }
}
