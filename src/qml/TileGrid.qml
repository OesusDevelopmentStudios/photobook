// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// Square tiles of the size chosen in the sidebar, as many in a row as fit. Ctrl+wheel resizes them; the top tile
// stays in view, also when the width changes.
GridView {
    id: grid

    required property LibraryView libraryView

    readonly property real tileWidth: libraryView.tileSize * Kirigami.Units.gridUnit
    readonly property int columns: columnsFor(width)
    readonly property real thumbnailSize: tileWidth - Kirigami.Units.smallSpacing * 2  // the tile's padding
    readonly property bool largeThumbnails:
        libraryView.needsLargeThumbnail(thumbnailSize * Screen.devicePixelRatio)

    // As TileRowsView's; null while it is out of sight
    function tileAt(row: int): Item {
        return itemAtIndex(row);
    }

    // As the tiles were last laid out
    property real laidOutCellHeight: 0
    property int laidOutColumns: 1
    // As TileRowsView's: the tile kept at the last new cell size, while it is still in the top row
    property int keptTile: -1

    // The row mostly in view at the top; -1 for none, or in the gap above the first row. Found by the tiles' places,
    // still those of the last layout while the cells have a new size already: originY is only estimated then.
    function laidOutTopRow(): int {
        const first = itemAtIndex(0);
        if (laidOutCellHeight <= 0 || (first !== null && contentY < first.y)) {
            return -1;
        }

        for (let y = contentY; y < contentY + height; y += cellHeight / 2) {
            const index = indexAt(1, y);
            if (index >= 0) {
                const below = Math.round((itemAtIndex(index).y - contentY) / laidOutCellHeight);
                return Math.floor(index / laidOutColumns) - below;
            }
        }

        return -1;
    }

    // Keeps the top row's tile there after each new cell size, which comes with new columns too. At the very top, the
    // grid stays as it is, with the gap above the first row.
    function layOutCells() {
        const topRow = laidOutTopRow();
        if (topRow < 0) {
            keptTile = -1;
        } else if (keptTile < 0 || Math.floor(keptTile / laidOutColumns) !== topRow) {
            keptTile = topRow * laidOutColumns;
        }

        laidOutCellHeight = cellHeight;
        laidOutColumns = columnsFor(width);
        forceLayout();
        positionViewAtIndex(keptTile, GridView.Beginning);  // none for -1
    }

    function columnsFor(width: real): int {
        return Math.max(1, Math.floor(width / tileWidth));
    }

    anchors.leftMargin: Kirigami.Units.smallSpacing
    anchors.rightMargin: Kirigami.Units.smallSpacing
    // Flickable margins at the top and bottom, not anchors, so the gap scrolls with the tiles.
    topMargin: Kirigami.Units.smallSpacing
    bottomMargin: Kirigami.Units.smallSpacing
    clip: true
    cellWidth: width / columnsFor(width)  // not by columns, which may still be the last ones: it would change twice
    cellHeight: cellWidth
    reuseItems: true

    onCellHeightChanged: layOutCells()  // it follows the width, so both are up to date

    Controls.ScrollBar.vertical: Controls.ScrollBar {}

    TileSizeWheel {
        libraryView: grid.libraryView
    }
}
