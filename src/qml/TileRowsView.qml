// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQml.Models
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// The library's grid: square tiles of the size chosen in the sidebar, as many in a row as fit, in the rows TileRows lays
// out, each group under its heading; the heading of the group at the top stays there. Ctrl+wheel resizes the tiles; the
// top tile stays in view, also when the width changes.
TableView {
    id: grid

    required property LibraryView libraryView
    property alias sourceModel: tileRows.sourceModel
    // Made for each item, with the source's roles and its row there as sourceRow
    required property Component tile
    property bool edgesFade: true  // at the top and bottom while there is more to scroll to
    property bool loadingMore: false  // a busy indicator under the last row
    property real tileExtraHeight: 0  // below each tile's square, e.g. for a name

    readonly property real tileWidth: libraryView.tileSize * Kirigami.Units.gridUnit
    readonly property int tileColumns: Math.max(1, Math.floor(width / tileWidth))
    readonly property real cellWidth: width / tileColumns
    readonly property real cellHeight: cellWidth + tileExtraHeight
    readonly property real thumbnailSize: cellWidth - Kirigami.Units.smallSpacing * 2  // the tile's padding
    readonly property bool largeThumbnails:
        libraryView.needsLargeThumbnail(thumbnailSize * Screen.devicePixelRatio)
    readonly property real headingHeight: pinnedHeadingContent.implicitHeight + Kirigami.Units.largeSpacing * 2

    // null while it is out of sight
    function tileAt(sourceRow: int): Item {
        return itemAtCell(tileRows.cellOf(sourceRow));
    }

    // Below the pinned heading if its group has one. Laid out first, as the rows or their sizes may have just changed.
    // A row out of sight has only an estimated place: once there and laid out, it is placed again, exactly.
    function positionViewAtTile(sourceRow: int, mode: int) {
        const cell = tileRows.cellOf(sourceRow);
        if (cell.y < 0) {
            return;
        }

        const above = tileRows.headingAt(cell.y).length > 0 ? headingHeight : 0;
        const area = Qt.rect(0, -above, cellWidth, cellHeight + above);
        forceLayout();
        positionViewAtCell(cell, mode, Qt.point(0, 0), area);
        forceLayout();
        positionViewAtCell(cell, mode, Qt.point(0, 0), area);
    }

    // The source row of the first tile in the row mostly in view at the top, below the pinned heading, as the rows are
    // laid out now; -1 for none
    function topTile(): int {
        // Not in the margin above the first row
        const top = Math.max(0, contentY + (pinnedHeading.visible ? pinnedHeading.y + pinnedHeading.height : 0));
        let row = cellAtPosition(1, top + rowHeight(cellAtPosition(1, top).y) / 2).y;
        if (tileRows.isHeading(row)) {
            ++row;
        }

        return tileRows.sourceRowAt(row, 0);
    }

    // Places of rows laid out yet or not: rows are as high as their kind. After a jump the table places them by an
    // estimate, so they are counted from a row it has laid out.
    function placeOf(row: int, laidOut: int): real {
        const known = itemAtCell(Qt.point(0, laidOut));
        return known === null ? -1 : known.y + countedPlace(row) - countedPlace(laidOut);
    }

    function countedPlace(row: int): real {
        return row * cellHeight - tileRows.headingsBefore(row) * (cellHeight - headingHeight);
    }

    // The pinned heading's: the next heading pushes it out.
    function pinnedHeadingY(top: real, firstRow: int): real {
        const next = tileRows.nextHeading(firstRow);
        return next < 0 ? 0 : Math.min(0, placeOf(next, firstRow) - top - headingHeight);
    }

    // Whatever changes the rows, e.g. another grouping
    function keepTopTile(change) {
        const top = topTile();
        change();
        positionViewAtTile(top, TableView.AlignTop);
    }

    // The tile kept at the last new cell size while it is still in the top row, else that row's first: so the grid does
    // not creep up while its width goes to and fro.
    property int keptTile: -1

    function tileToKeep(): int {
        const top = topTile();
        return keptTile >= 0 && tileRows.cellOf(keptTile).y === tileRows.cellOf(top).y ? keptTile : top;
    }

    // After each new cell size, which comes with new columns too (read in its handler, it is up to date: in theirs,
    // it is not yet). No layout is forced while the grid is made (no top tile yet): the chooser has no tile then.
    function layOutCells() {
        keptTile = tileToKeep();
        tileRows.columns = tileColumns;
        positionViewAtTile(keptTile, TableView.AlignTop);
    }

    // E.g. after another order
    function showFromTheTop() {
        contentY = originY - topMargin;
        forceLayout();
    }

    // As TileGrid's
    function resizeTiles(resize) {
        keepTopTile(resize);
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
    rowHeightProvider: row => tileRows.isHeading(row) ? headingHeight : cellHeight

    model: TileRows {
        id: tileRows
    }

    delegate: DelegateChooser {
        role: "cellKind"

        DelegateChoice {
            roleValue: TileRows.CellKind.Tile
            delegate: grid.tile
        }

        // Over the whole row: the cells after it are empty.
        DelegateChoice {
            roleValue: TileRows.CellKind.Heading

            Item {
                id: headingCell

                required property string heading

                GroupHeading {
                    x: Kirigami.Units.smallSpacing  // as the tiles' frames
                    width: grid.width - Kirigami.Units.smallSpacing * 2
                    anchors.verticalCenter: parent.verticalCenter
                    text: headingCell.heading
                }
            }
        }

        DelegateChoice {
            Item {}
        }
    }

    onCellWidthChanged: layOutCells()

    Controls.ScrollBar.vertical: Controls.ScrollBar {
        id: scrollBar

        z: 1  // over the pinned heading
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

    // On the view, not in its content, which scrolls, as the edge fades. Not at the very top, where the heading itself is.
    // Clicks stop here: the tiles under it are hidden.
    Rectangle {
        id: pinnedHeading

        readonly property string text: tileRows.headingAt(grid.topRow)

        objectName: "pinnedHeading"
        parent: grid
        width: grid.width  // as far as the heading rows, under the scroll bar
        height: grid.headingHeight
        y: grid.pinnedHeadingY(grid.contentY, grid.topRow)
        visible: text.length > 0 && !grid.atYBeginning
        color: Kirigami.Theme.backgroundColor

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
        }

        GroupHeading {
            id: pinnedHeadingContent

            x: Kirigami.Units.smallSpacing
            width: grid.width - Kirigami.Units.smallSpacing * 2
            anchors.verticalCenter: parent.verticalCenter
            text: pinnedHeading.text
        }
    }

    // The pinned heading marks the top edge itself; under it, the fade would dim the next heading.
    EdgeFade {
        parent: grid
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.rightMargin: scrollBar.width  // the scroll bar stays sharp
        visible: grid.edgesFade
        shown: !grid.atYBeginning && !pinnedHeading.visible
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
