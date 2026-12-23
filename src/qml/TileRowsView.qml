// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQml.Models
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// The library's grid: square tiles of the size chosen in the sidebar, as many in a row as fit, in the rows TileRows lays
// out. Ctrl+wheel resizes them; the top tile stays in view, also when the width changes.
TableView {
    id: grid

    required property LibraryView libraryView
    property alias sourceModel: tileRows.sourceModel
    // Made for each item, with the source's roles and its row there as sourceRow
    required property Component tile
    property bool edgesFade: true  // at the top and bottom while there is more to scroll to
    property bool loadingMore: false  // a busy indicator under the last row

    readonly property real tileWidth: libraryView.tileSize * Kirigami.Units.gridUnit
    readonly property int tileColumns: Math.max(1, Math.floor(width / tileWidth))
    readonly property real cellWidth: width / tileColumns
    readonly property real cellHeight: cellWidth
    readonly property real thumbnailSize: cellWidth - Kirigami.Units.smallSpacing * 2  // the tile's padding
    readonly property bool largeThumbnails:
        libraryView.needsLargeThumbnail(thumbnailSize * Screen.devicePixelRatio)

    // null while it is out of sight
    function tileAt(sourceRow: int): Item {
        return itemAtCell(tileRows.cellOf(sourceRow));
    }

    // Laid out first, as the rows or their sizes may have just changed. A row out of sight has only an estimated place:
    // once there and laid out, it is placed again, exactly.
    function positionViewAtTile(sourceRow: int, mode: int) {
        const cell = tileRows.cellOf(sourceRow);
        if (cell.y < 0) {
            return;
        }

        forceLayout();
        positionViewAtCell(cell, mode);
        forceLayout();
        positionViewAtCell(cell, mode);
    }

    // The source row of the first tile in the row mostly in view at the top, as the rows are laid out now; -1 for none
    function topTile(): int {
        const cell = cellAtPosition(1, contentY + rowHeight(topRow) / 2);
        return tileRows.sourceRowAt(cell.y, 0);
    }

    // After each new cell size, which comes with new columns too (read in its handler, it is up to date: in theirs,
    // it is not yet)
    function layOutCells() {
        const top = topTile();
        tileRows.columns = tileColumns;
        positionViewAtTile(top, TableView.AlignTop);
    }

    // As TileGrid's: the tiles' new size changes the columns, and the top tile stays in view.
    function resizeTiles(resize) {
        resize();
    }

    anchors.leftMargin: Kirigami.Units.smallSpacing
    anchors.rightMargin: Kirigami.Units.smallSpacing
    // Flickable margins at the top and bottom, not anchors, so the gap scrolls with the tiles.
    topMargin: Kirigami.Units.smallSpacing
    bottomMargin: Kirigami.Units.smallSpacing + (loadingMore ? Kirigami.Units.gridUnit * 3 : 0)
    clip: true
    flickableDirection: Flickable.VerticalFlick
    reuseItems: true
    animate: false  // keeping a tile in place is no scroll
    columnWidthProvider: () => cellWidth
    rowHeightProvider: () => cellHeight

    model: TileRows {
        id: tileRows
    }

    delegate: DelegateChooser {
        role: "cellKind"

        DelegateChoice {
            roleValue: TileRows.CellKind.Tile
            delegate: grid.tile
        }

        DelegateChoice {
            Item {}
        }
    }

    onCellWidthChanged: layOutCells()

    Controls.ScrollBar.vertical: Controls.ScrollBar {
        id: scrollBar
    }

    // Accepts touchpads too: some mice report themselves as touchpads.
    WheelHandler {
        target: null
        acceptedModifiers: Qt.ControlModifier
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => grid.libraryView.resizeTilesBySteps(event.angleDelta.y / 120)  // 120: one notch
    }

    // In the content, which scrolls: below the last row
    Controls.BusyIndicator {
        x: (grid.width - width) / 2
        y: grid.contentHeight + (Kirigami.Units.gridUnit * 3 - height) / 2
        running: grid.loadingMore
        visible: running
    }

    // On the view, not in its content, which scrolls
    EdgeFade {
        parent: grid
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.rightMargin: scrollBar.width  // the scroll bar stays sharp
        visible: grid.edgesFade
        shown: !grid.atYBeginning
    }

    EdgeFade {
        parent: grid
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.rightMargin: scrollBar.width
        visible: grid.edgesFade
        shown: !grid.atYEnd
        rotation: 180  // opaque at the bottom
    }
}
