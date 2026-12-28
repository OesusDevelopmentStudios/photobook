// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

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

    TestCase {
        name: "TileGrid"
        when: windowShown

        readonly property LibraryView libraryView: TestServices.libraryView
        property int tileSizeBefore

        Component {
            id: gridComponent

            TileGrid {
                libraryView: TestServices.libraryView
                width: 300
                height: 300
                model: 30
                delegate: Item {
                    width: GridView.view.cellWidth
                    height: GridView.view.cellHeight
                }
            }
        }

        Component {
            id: sliderComponent

            TileSizeSlider {
                libraryView: TestServices.libraryView
                width: 200
            }
        }

        function initTestCase() {
            tileSizeBefore = libraryView.tileSize;
        }

        function init() {
            libraryView.tileSize = libraryView.minimumTileSize;
        }

        function cleanupTestCase() {
            libraryView.tileSize = tileSizeBefore;
        }

        function shownGrid(properties: var): TileGrid {
            const grid = createTemporaryObject(gridComponent, root, properties);
            tryVerify(() => grid.itemAtIndex(0) !== null);
            return grid;
        }

        // As many as fit, together as wide as the grid
        function test_fillsTheRowsWithTilesOfTheChosenSize() {
            const tile = Kirigami.Units.gridUnit * libraryView.minimumTileSize;
            const grid = shownGrid({width: tile * 3.5});

            compare(grid.columns, 3);
            fuzzyCompare(grid.cellWidth * 3, grid.width, 0.1);
            compare(grid.cellHeight, grid.cellWidth);

            grid.width = tile / 2;
            compare(grid.columns, 1);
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
            ];
        }

        function test_ctrlWheelKeepsTheTopTileInPlace(data) {
            const grid = shownGrid();
            compare(grid.columns, 2);
            grid.contentY = grid.originY + grid.cellHeight * data.rowsScrolled;

            for (let notch = 0; notch < 10 && grid.columns === 2; ++notch) {
                mouseWheel(grid, grid.width / 2, grid.height / 2, 0, 120, Qt.NoButton, Qt.ControlModifier);
            }

            compare(grid.columns, 1);
            grid.forceLayout();  // else the tiles may still be where they were
            compare(grid.indexAt(grid.cellWidth / 2, grid.contentY + grid.cellHeight / 2), data.topTile);
            fuzzyCompare(grid.itemAtIndex(data.topTile).y - grid.contentY, 0, grid.topMargin);  // its row at the top
        }

        function topTile(grid: TileGrid): int {
            grid.forceLayout();
            return grid.indexAt(grid.cellWidth / 2, grid.contentY + grid.cellHeight / 2);
        }

        // A narrower window too, or a sidebar beside it
        function test_keepsTheTopTileForAnotherWidth() {
            const tile = Kirigami.Units.gridUnit * libraryView.minimumTileSize;
            const grid = shownGrid({width: tile * 3.5});
            grid.positionViewAtIndex(15, GridView.Beginning);

            grid.width = tile * 2.5;

            compare(grid.columns, 2);
            compare(topTile(grid), 14);  // its row's first
            fuzzyCompare(grid.itemAtIndex(15).y - grid.contentY, 0, grid.topMargin);
        }

        // As while the sidebar beside it is dragged to and fro
        function test_keepsTheTopTileThroughManyWidths() {
            const tile = Kirigami.Units.gridUnit * libraryView.minimumTileSize;
            const grid = shownGrid({width: tile * 3.5});
            grid.positionViewAtIndex(15, GridView.Beginning);

            for (let round = 0; round < 3; ++round) {
                for (const columns of [2, 1, 2, 3, 7, 3]) {
                    grid.width = tile * (columns + 0.5);
                    compare(grid.columns, columns);
                }
            }

            compare(topTile(grid), 15);
            fuzzyCompare(grid.itemAtIndex(15).y - grid.contentY, 0, grid.topMargin);
        }

        // The tile kept before is out of sight by then.
        function test_keepsTheTopTileScrolledToSinceTheLastWidth() {
            const tile = Kirigami.Units.gridUnit * libraryView.minimumTileSize;
            const grid = shownGrid({width: tile * 3.5});
            grid.positionViewAtIndex(15, GridView.Beginning);
            grid.width = tile * 2.5;
            grid.positionViewAtIndex(4, GridView.Beginning);

            grid.width = tile * 1.5;

            compare(topTile(grid), 4);
        }

        // The row is found also among cells of very different sizes.
        function test_keepsTheTopTileFromTheLargestToTheSmallestSize() {
            const grid = shownGrid({width: 550});
            libraryView.tileSize = libraryView.maximumTileSize;
            const columns = grid.columns;
            grid.positionViewAtIndex(columns * 3, GridView.Beginning);

            libraryView.tileSize = libraryView.minimumTileSize;

            verify(grid.columns > columns);
            compare(topTile(grid), Math.floor(columns * 3 / grid.columns) * grid.columns);
        }

        // As when a page is made and laid out in steps
        function test_startsAtTheVeryTop() {
            const grid = createTemporaryObject(gridComponent, root, {width: 100});
            grid.width = 200;
            grid.width = 300;

            tryCompare(grid, "contentY", -grid.topMargin);
        }

        // With the gap above the first row
        function test_staysAtTheVeryTopForAnotherWidth() {
            const grid = shownGrid();
            tryCompare(grid, "contentY", -grid.topMargin);

            grid.width = 200;
            grid.forceLayout();

            compare(grid.contentY, -grid.topMargin);
        }

        function test_theSliderSetsTheSize() {
            const section = createTemporaryObject(sliderComponent, root);
            const slider = Array.from(section.children).find(child => child instanceof Controls.Slider);

            mouseClick(slider, slider.width - 1, slider.height / 2);

            compare(libraryView.tileSize, libraryView.maximumTileSize);
        }

        function test_theSliderFollowsTheSize() {
            const section = createTemporaryObject(sliderComponent, root);
            const slider = Array.from(section.children).find(child => child instanceof Controls.Slider);
            compare(slider.value, libraryView.minimumTileSize);

            libraryView.resizeTilesBySteps(5);

            compare(slider.value, libraryView.minimumTileSize + 5);
        }
    }
}
