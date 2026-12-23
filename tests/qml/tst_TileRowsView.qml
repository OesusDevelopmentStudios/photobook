// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

Item {
    id: root

    width: 600
    height: 400

    ListModel {
        id: items
    }

    TestCase {
        name: "TileRowsView"
        when: windowShown

        readonly property LibraryView libraryView: TestServices.libraryView
        readonly property real tile: Kirigami.Units.gridUnit * libraryView.minimumTileSize
        property int tileSizeBefore

        Component {
            id: gridComponent

            TileRowsView {
                libraryView: TestServices.libraryView
                width: 300
                height: 300
                sourceModel: items
                tile: Rectangle {
                    required property int sourceRow
                    required property string name

                    objectName: "tile_" + name
                }
            }
        }

        function initTestCase() {
            tileSizeBefore = libraryView.tileSize;
        }

        function init() {
            failOnWarning(/failed loading/);  // a cell without a delegate, or one made before its tile is known
            libraryView.tileSize = libraryView.minimumTileSize;
            items.clear();
            for (let i = 0; i < 30; ++i) {
                items.append({name: "i" + i});
            }
        }

        function cleanupTestCase() {
            libraryView.tileSize = tileSizeBefore;
        }

        function shownGrid(properties: var): TileRowsView {
            const grid = createTemporaryObject(gridComponent, root, properties);
            tryVerify(() => grid.tileAt(0) !== null);
            return grid;
        }

        // The top one first
        function edgeFades(grid: TileRowsView): var {
            return Array.from(grid.children).filter(child => child instanceof EdgeFade && child.visible)
                .sort((one, other) => one.y - other.y);
        }

        // As many as fit, together as wide as the grid; the last row's place after its tiles stays empty.
        function test_fillsTheRowsWithTilesOfTheChosenSize() {
            const grid = shownGrid({width: tile * 3.5});

            compare(grid.tileColumns, 3);
            fuzzyCompare(grid.cellWidth * 3, grid.width, 0.1);
            compare(grid.cellHeight, grid.cellWidth);
            const fifth = grid.tileAt(4);
            compare(fifth.objectName, "tile_i4");
            compare(fifth.sourceRow, 4);
            fuzzyCompare(fifth.x, grid.cellWidth, 0.1);
            fuzzyCompare(fifth.y, grid.cellHeight, 0.1);
            fuzzyCompare(fifth.width, grid.cellWidth, 0.1);

            grid.width = tile * 3.9;  // still three
            compare(grid.tileColumns, 3);
            fuzzyCompare(grid.tileAt(4).x, grid.width / 3, 0.1);
            fuzzyCompare(grid.tileAt(4).width, grid.width / 3, 0.1);

            grid.width = tile / 2;
            compare(grid.tileColumns, 1);
        }

        function test_leavesThePlaceAfterTheLastTileEmpty() {
            items.remove(29);
            const grid = shownGrid({width: tile * 3.5});  // 29 in rows of 3: two places left in the last row
            grid.positionViewAtTile(28, TableView.Contain);
            tryVerify(() => grid.tileAt(28) !== null);

            const empty = grid.itemAtCell(Qt.point(2, 9));
            verify(empty !== null);
            compare(empty.objectName, "");
        }

        function test_largeTilesNeedTheLargeThumbnail() {
            const grid = shownGrid();
            verify(!grid.largeThumbnails);

            libraryView.tileSize = libraryView.maximumTileSize;

            verify(grid.largeThumbnails);
        }

        // The other tiles flow around it. The top row is the one mostly in view.
        function test_ctrlWheelKeepsTheTopTileInPlace_data() {
            return [
                {tag: "row at the top", rowsScrolled: 1, topTile: 2},
                {tag: "row mostly scrolled out", rowsScrolled: 0.75, topTile: 2},
                {tag: "row mostly in view", rowsScrolled: 0.25, topTile: 0},
                {tag: "further down", rowsScrolled: 6, topTile: 12},
            ];
        }

        function test_ctrlWheelKeepsTheTopTileInPlace(data) {
            const grid = shownGrid();
            compare(grid.tileColumns, 2);
            grid.contentY = grid.originY + grid.cellHeight * data.rowsScrolled;
            grid.forceLayout();  // as a frame would
            compare(grid.topTile(), data.topTile);

            for (let notch = 0; notch < 10 && grid.tileColumns === 2; ++notch) {
                mouseWheel(grid, grid.width / 2, grid.height / 2, 0, 120, Qt.NoButton, Qt.ControlModifier);
            }

            compare(grid.tileColumns, 1);
            compare(grid.topTile(), data.topTile);
            fuzzyCompare(grid.tileAt(data.topTile).y - grid.contentY, 0, grid.topMargin);  // its row at the top
        }

        // A narrower window too
        function test_keepsTheTopTileForAnotherWidth() {
            const grid = shownGrid({width: tile * 3.5});
            grid.positionViewAtTile(15, TableView.AlignTop);
            grid.forceLayout();
            compare(grid.topTile(), 15);

            grid.width = tile * 2.5;

            compare(grid.tileColumns, 2);
            compare(grid.topTile(), 14);  // its row's first
            fuzzyCompare(grid.tileAt(15).y - grid.contentY, 0, grid.topMargin);
        }

        // Even if out of sight while it changes
        function test_tilesShowTheirItemsChanges() {
            const grid = shownGrid();
            items.setProperty(1, "name", "renamed");

            compare(grid.tileAt(1).objectName, "tile_renamed");

            items.setProperty(25, "name", "far");
            grid.positionViewAtTile(25, TableView.Contain);
            tryVerify(() => grid.tileAt(25) !== null);
            compare(grid.tileAt(25).objectName, "tile_far");
        }

        function test_showsAnotherPageOfItems() {
            const grid = shownGrid();
            items.append({name: "next"});

            grid.positionViewAtTile(30, TableView.Contain);

            tryVerify(() => grid.tileAt(30) !== null);
            compare(grid.tileAt(30).objectName, "tile_next");
            compare(grid.rows, 16);
        }

        function test_bringsATileIntoView() {
            const grid = shownGrid();

            grid.positionViewAtTile(29, TableView.Contain);

            tryVerify(() => grid.tileAt(29) !== null);
            const tile = grid.tileAt(29);
            verify(tile.y >= grid.contentY && tile.y + tile.height <= grid.contentY + grid.height + 1);
            grid.positionViewAtTile(99, TableView.Contain);  // not there: nothing happens
        }

        // Under the last row, scrolled to with it
        function test_showsMoreIsLoadingUnderTheLastRow() {
            const grid = shownGrid({loadingMore: true});
            const busy = Array.from(grid.contentItem.children).find(child => child instanceof Controls.BusyIndicator);
            verify(busy.visible);
            verify(busy.y >= grid.contentHeight);
            verify(busy.y + busy.height <= grid.contentHeight + grid.bottomMargin);

            grid.loadingMore = false;

            verify(!busy.visible);
            compare(grid.bottomMargin, Kirigami.Units.smallSpacing);
        }

        // So the first and last rows are never covered
        function test_fadesWhereThereIsMoreToScrollTo() {
            const grid = shownGrid();
            const [top, bottom] = edgeFades(grid);
            compare(top.y, 0);
            compare(bottom.y + bottom.height, grid.height);
            verify(top.width < grid.width, "the scroll bar stays sharp");

            compare([top.shown, bottom.shown], [false, true]);
            grid.contentY = grid.originY + grid.cellHeight;
            compare([top.shown, bottom.shown], [true, true]);
            compare(top.y, 0);  // it does not scroll along
            grid.contentY = grid.originY + grid.contentHeight - grid.height + grid.bottomMargin + grid.topMargin;
            compare([top.shown, bottom.shown], [true, false]);
        }

        function test_fadesOnlyIfWanted() {
            compare(edgeFades(shownGrid({edgesFade: false})).length, 0);
        }
    }
}
