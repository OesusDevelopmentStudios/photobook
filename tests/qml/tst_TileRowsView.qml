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

    // 2024: g0 to g6, 2023: g7 to g15
    ListModel {
        id: groupedItems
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
                    property int taps: 0

                    objectName: "tile_" + name

                    TapHandler {
                        onTapped: parent.taps++
                    }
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
            groupedItems.clear();
            for (let i = 0; i < 16; ++i) {
                groupedItems.append({name: "g" + i, group: i < 7 ? "2024" : "2023"});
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
        // Two columns: the heading of 2024, four rows, the heading of 2023, five rows
        function groupedGrid(): TileRowsView {
            const grid = shownGrid({sourceModel: groupedItems});
            compare(grid.tileColumns, 2);
            return grid;
        }

        function headingText(cell: Item): string {
            return findChild(cell, "") !== null ? Array.from(cell.children)[0].text : "";
        }

        function pinned(grid: TileRowsView): Item {
            return Array.from(grid.children).find(child => child.objectName === "pinnedHeading");
        }

        // In steps, as one scrolls: a jump makes the table place the rows by an estimate.
        function scrollTo(grid: TileRowsView, y: real) {
            while (grid.contentY !== y) {
                const step = grid.height / 3;
                grid.contentY = Math.abs(y - grid.contentY) < step ? y : grid.contentY + Math.sign(y - grid.contentY) * step;
                grid.forceLayout();  // as a frame would
            }
        }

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

        // E.g. for an album's name under its cover
        function test_makesRoomUnderEachTile() {
            const grid = shownGrid({width: tile * 2.5, tileExtraHeight: 30});

            compare(grid.cellHeight, grid.cellWidth + 30);
            fuzzyCompare(grid.tileAt(2).y, grid.cellWidth + 30, 0.5);
            compare(grid.thumbnailSize, grid.cellWidth - Kirigami.Units.smallSpacing * 2);
        }

        function test_showsFromTheTop() {
            const grid = shownGrid();
            scrollTo(grid, grid.cellHeight * 4);

            grid.showFromTheTop();

            compare(grid.contentY, grid.originY - grid.topMargin);
            verify(grid.tileAt(0) !== null);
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

        // As while a sidebar beside it is dragged to and fro
        function test_keepsTheTopTileThroughManyWidths() {
            const grid = shownGrid({width: tile * 3.5});
            grid.positionViewAtTile(15, TableView.AlignTop);
            grid.forceLayout();

            for (let round = 0; round < 3; ++round) {
                for (const columns of [2, 1, 2, 3]) {
                    grid.width = tile * (columns + 0.5);
                    compare(grid.tileColumns, columns);
                }
            }

            compare(grid.topTile(), 15);
            fuzzyCompare(grid.tileAt(15).y - grid.contentY, 0, grid.topMargin);
        }

        // The tile kept before is out of sight by then.
        function test_keepsTheTopTileScrolledToSinceTheLastWidth() {
            const grid = shownGrid({width: tile * 3.5});
            grid.positionViewAtTile(15, TableView.AlignTop);
            grid.width = tile * 2.5;
            grid.positionViewAtTile(4, TableView.AlignTop);
            grid.forceLayout();

            grid.width = tile * 1.5;

            compare(grid.topTile(), 4);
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

        // On a row of its own, lower than the tiles, its line to the right edge
        function test_startsEachGroupWithItsHeading() {
            const grid = groupedGrid();
            const heading = grid.itemAtCell(Qt.point(0, 0));

            compare(headingText(heading), "2024");
            verify(grid.headingHeight < grid.cellHeight);
            fuzzyCompare(grid.tileAt(0).y, grid.headingHeight, 0.5);
            fuzzyCompare(Array.from(heading.children)[0].width, grid.width - Kirigami.Units.smallSpacing * 2, 0.5);
            grid.positionViewAtTile(7, TableView.Contain);
            tryVerify(() => grid.tileAt(7) !== null);
            fuzzyCompare(grid.tileAt(7).y, grid.headingHeight * 2 + grid.cellHeight * 4, 0.5);
            compare(headingText(grid.itemAtCell(Qt.point(0, 5))), "2023");
        }

        // Until the next heading pushes it out
        function test_pinsTheHeadingOfTheGroupAtTheTop() {
            const grid = groupedGrid();
            const heading = pinned(grid);
            verify(!heading.visible);  // the heading itself is there

            scrollTo(grid, grid.headingHeight + grid.cellHeight * 1.5);
            compare([heading.visible, heading.text, heading.y], [true, "2024", 0]);

            const next = grid.headingHeight + grid.cellHeight * 4;  // where the heading of 2023 is
            scrollTo(grid, next - grid.headingHeight / 2);
            compare(heading.text, "2024");
            fuzzyCompare(heading.y, -grid.headingHeight / 2, 0.5);

            scrollTo(grid, next + grid.cellHeight);
            compare([heading.visible, heading.text, heading.y], [true, "2023", 0]);
        }

        // Its heading is the top row's, as the table placed the rows.
        function test_pinsTheRightHeadingAfterAJump() {
            const grid = groupedGrid();

            grid.contentY = grid.contentHeight - grid.height;
            grid.forceLayout();

            compare(pinned(grid).text, "2023");
            compare(pinned(grid).y, 0);
            grid.contentY = grid.originY + grid.headingHeight + grid.cellHeight;
            grid.forceLayout();
            compare(pinned(grid).text, "2024");

            // The heading of 2023 as the table placed it pushes the pinned one.
            grid.positionViewAtCell(Qt.point(0, 5), TableView.AlignBottom);
            grid.forceLayout();
            const next = grid.itemAtCell(Qt.point(0, 5));
            scrollTo(grid, next.y - grid.headingHeight / 2);
            compare(pinned(grid).text, "2024");
            fuzzyCompare(pinned(grid).y, -grid.headingHeight / 2, 0.5);
        }

        // As far as the heading rows: under the scroll bar, which stays above it
        function test_thePinnedHeadingReachesTheRightEdge() {
            const grid = groupedGrid();
            scrollTo(grid, grid.headingHeight + grid.cellHeight);
            const heading = pinned(grid);
            const row = Array.from(heading.children).find(child => child instanceof GroupHeading);

            compare(heading.width, grid.width);
            verify(!heading.clip);
            fuzzyCompare(row.x + row.width, grid.width - Kirigami.Units.smallSpacing, 0.5);
            verify(grid.Controls.ScrollBar.vertical.z > heading.z);
        }

        function test_hasNoPinnedHeadingWithoutGroups() {
            const grid = shownGrid();
            scrollTo(grid, grid.cellHeight * 2);

            verify(!pinned(grid).visible);
            compare(grid.headingHeight > 0, true);
            fuzzyCompare(grid.tileAt(4).y, grid.cellHeight * 2, 0.5);
        }

        // The tiles under it are hidden.
        function test_thePinnedHeadingTakesTheClicks() {
            const grid = groupedGrid();
            scrollTo(grid, grid.headingHeight + grid.cellHeight * 0.5);  // the first row half under it

            mouseClick(pinned(grid), grid.cellWidth / 2, grid.headingHeight / 2);
            mouseClick(grid, grid.cellWidth / 2, grid.headingHeight + grid.cellHeight);

            compare(grid.tileAt(0).taps, 0);
            compare(grid.tileAt(2).taps, 1);  // below it, as ever
        }

        // The top row is the one mostly in view below the pinned heading; a heading row is passed for its first tile.
        function test_findsTheTopTileBelowThePinnedHeading() {
            const grid = groupedGrid();
            compare(grid.topTile(), 0);

            scrollTo(grid, grid.headingHeight + grid.cellHeight * 0.46);  // row 1 mostly hidden under it
            compare(grid.topTile(), 2);
            scrollTo(grid, grid.headingHeight + grid.cellHeight * 1.2);  // row 2 still mostly in view below it
            compare(grid.topTile(), 2);
            scrollTo(grid, grid.headingHeight + grid.cellHeight * 1.5);
            compare(grid.topTile(), 4);

            scrollTo(grid, grid.headingHeight + grid.cellHeight * 4 + 2);  // the heading of 2023 just under it
            compare(pinned(grid).text, "2023");
            compare(grid.topTile(), 7);
        }

        function test_bringsATileIntoViewBelowThePinnedHeading() {
            const grid = groupedGrid();

            grid.positionViewAtTile(10, TableView.AlignTop);

            tryVerify(() => grid.tileAt(10) !== null);
            fuzzyCompare(grid.tileAt(10).y - grid.contentY, grid.headingHeight, 0.5);
            compare(grid.topTile(), 9);  // its row's first
            scrollTo(grid, grid.contentHeight - grid.height);
            grid.positionViewAtTile(8, TableView.Contain);
            verify(grid.tileAt(8).y - grid.contentY >= grid.headingHeight - 0.5);
        }

        function test_keepsTheTopTileWhenTheGroupsChange() {
            const grid = groupedGrid();
            grid.positionViewAtTile(9, TableView.AlignTop);
            compare(grid.topTile(), 9);

            grid.keepTopTile(() => {
                for (let i = 0; i < groupedItems.count; ++i) {
                    groupedItems.setProperty(i, "group", "");
                }
            });

            compare(grid.topTile(), 8);  // its row's first now
            fuzzyCompare(grid.tileAt(9).y - grid.contentY, 0, 0.5);
            verify(!pinned(grid).visible);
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

        function test_doesNotFadeUnderThePinnedHeading() {
            const grid = groupedGrid();
            const [top] = edgeFades(grid);
            scrollTo(grid, grid.headingHeight + grid.cellHeight);

            verify(pinned(grid).visible);
            verify(!top.shown);
            compare(edgeFades(shownGrid()).length, 2);
        }

        function test_fadesOnlyIfWanted() {
            compare(edgeFades(shownGrid({edgesFade: false})).length, 0);
        }
    }
}
