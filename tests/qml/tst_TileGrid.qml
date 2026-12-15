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

        SignalSpy {
            id: sizeRequests

            signalName: "sizeRequested"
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

        function edgeFades(grid: TileGrid): var {
            return Array.from(grid.children).filter(child => child instanceof EdgeFade && child.visible);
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
            grid.contentY = grid.originY + grid.contentHeight - grid.height + grid.bottomMargin;
            compare([top.shown, bottom.shown], [true, false]);
        }

        function test_fadesOnlyIfWanted() {
            compare(edgeFades(shownGrid({edgesFade: false})).length, 0);
        }

        // It asks: the page resizes the tiles, so that the grid can keep its place.
        function test_theSliderAsksForASize() {
            const section = createTemporaryObject(sliderComponent, root);
            const slider = Array.from(section.children).find(child => child instanceof Controls.Slider);
            sizeRequests.clear();
            sizeRequests.target = section;

            mouseClick(slider, slider.width - 1, slider.height / 2);

            compare(sizeRequests.count, 1);
            compare(sizeRequests.signalArguments[0][0], libraryView.maximumTileSize);
            compare(libraryView.tileSize, libraryView.minimumTileSize);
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
