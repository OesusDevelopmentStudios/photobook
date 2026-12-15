// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The album "trip" of media 11 to 16, for a user who may delete. One window for all tests: a window destroyed while
// its toolbar still builds its buttons fills the log.
Item {
    id: root

    Component {
        id: windowComponent

        Kirigami.ApplicationWindow {
            visible: true
            width: 900
            height: 600
            pageStack.initialPage: pageComponent  // made by the page stack, as the app's pages are
        }
    }

    // Made by the page stack from a component, as the app's pages are: such a page has no window while it is made.
    Component {
        id: pageComponent

        AlbumOverviewPage {
            album: TestServices.albumMedia
            libraryView: TestServices.libraryView
            connection: TestServices.deleterConnection
            mediaActions: TestServices.mediaActions
        }
    }

    TestCase {
        name: "AlbumOverviewPage"
        when: windowShown

        property Kirigami.ApplicationWindow window: null
        readonly property AlbumOverviewPage page: window?.pageStack.currentItem as AlbumOverviewPage ?? null
        readonly property GridView grid: window ? findChild(window, "albumGrid") : null

        Component {
            id: renameSpyComponent

            SignalSpy {
                signalName: "renameRequested"
            }
        }

        SignalSpy {
            id: openRequests

            signalName: "mediaOpenRequested"
        }

        property int tileSizeBefore

        function initTestCase() {
            tileSizeBefore = TestServices.libraryView.tileSize;
            tryVerify(() => TestServices.deleterConnection.mayDeleteMedia);
            window = windowComponent.createObject(root);
            openRequests.target = page;
        }

        function cleanupTestCase() {
            window.destroy();
        }

        function init() {
            page.highlightMediaId = -1;
            TestServices.openSampleAlbum();
            tryCompare(TestServices.albumMedia, "count", 6);
            tryVerify(() => grid.itemAtIndex(5) !== null);
            openRequests.clear();
        }

        function cleanup() {
            window.width = 900;
            window.height = 600;
            TestServices.libraryView.tileSize = tileSizeBefore;
            const menu = findChild(page, "tileMenu")?._desktopMenuItem;
            menu?.close();
            tryVerify(() => !findChild(page, "tileMenu")?._desktopMenuItem?.visible);
            tryVerify(() => !findChild(page, "removeDialog").visible);  // a closing popup takes the next click
        }

        function ids(): list<int> {
            const found = [];
            for (let row = 0; row < TestServices.albumMedia.count; ++row) {
                found.push(TestServices.albumMedia.mediaIdAt(row));
            }

            return found;
        }

        function editAction(): Kirigami.Action {
            return page.actions.find(action => action.text === "Edit");
        }

        // The middle of a grid cell, in the grid; the tiles move while dragged, the cells stay.
        function cellCenter(row: int): point {
            return grid.mapFromItem(grid.contentItem, (row % grid.columns + 0.5) * grid.cellWidth,
                                    (Math.floor(row / grid.columns) + 0.5) * grid.cellHeight);
        }

        // From the middle of a tile to a point in the grid, in steps, as a hand would; the button stays down.
        property point pointer

        function pressAndMove(fromRow: int, to: point) {
            pointer = cellCenter(fromRow);
            mousePress(grid, pointer.x, pointer.y);
            moveTo(to);
        }

        function moveTo(to: point) {
            const from = pointer;
            for (let step = 1; step <= 10; ++step) {
                mouseMove(grid, from.x + (to.x - from.x) * step / 10, from.y + (to.y - from.y) * step / 10);
            }

            pointer = to;
        }

        function release() {
            mouseRelease(grid, pointer.x, pointer.y);
        }

        // Once the grid has laid out the moves, which may take more than a frame on a busy machine
        function verifyPlaceholders(rows: list<int>) {
            tryVerify(() => JSON.stringify(placeholders()) === JSON.stringify(rows), 5000,
                      "empty places at " + JSON.stringify(placeholders()));
        }

        // Rows whose tile is an empty place, as the grid has laid out the moves so far
        function placeholders(): list<int> {
            const found = [];
            for (let row = 0; row < TestServices.albumMedia.count; ++row) {
                if (grid.itemAtIndex(row)?.placeholder) {
                    found.push(row);
                }
            }

            return found;
        }

        // As when opened from the viewer: the item it showed has a border, and nothing is selected.
        function test_highlightsTheItemItWasOpenedFor() {
            page.highlightShown = false;
            page.highlightMediaId = 15;
            TestServices.openSampleAlbum();
            tryCompare(TestServices.albumMedia, "count", 6);

            tryVerify(() => grid.itemAtIndex(4)?.highlighted ?? false);
            verify(!grid.itemAtIndex(3).highlighted);
            verify(!TestServices.albumMedia.selecting);
            verify(page.highlightShown);
        }

        // The other tiles flow around it, as in the library's grid. The top row is the one mostly in view.
        function test_ctrlWheelKeepsTheTopTileInPlace_data() {
            return [
                {tag: "row at the top", rowsScrolled: 1, topTile: 2},
                {tag: "row mostly scrolled out", rowsScrolled: 0.75, topTile: 2},
                {tag: "row mostly in view", rowsScrolled: 0.25, topTile: 0},
            ];
        }

        function test_ctrlWheelKeepsTheTopTileInPlace(data) {
            window.width = 300;
            window.height = 300;
            TestServices.libraryView.tileSize = TestServices.libraryView.minimumTileSize;
            tryCompare(grid, "columns", 2);
            grid.contentY = grid.originY + grid.cellHeight * data.rowsScrolled;

            for (let notch = 0; notch < 10 && grid.columns === 2; ++notch) {
                mouseWheel(grid, grid.width / 2, grid.height / 2, 0, 120, Qt.NoButton, Qt.ControlModifier);
            }

            compare(grid.columns, 1);
            grid.forceLayout();  // else the tiles may still be where they were
            compare(topTile(), data.topTile);
            fuzzyCompare(grid.itemAtIndex(data.topTile).y - grid.contentY, 0, grid.topMargin);  // its row at the top
        }

        function topTile(): int {
            return grid.indexAt(grid.cellWidth / 2, grid.contentY + grid.cellHeight / 2);
        }

        // Outside edit mode a drag moves nothing, and a click opens.
        function test_onlyEditModeMovesAndSelects() {
            const moves = TestServices.albumMoves().length;

            pressAndMove(4, cellCenter(1));
            release();
            mouseClick(grid.itemAtIndex(2), 10, 10, Qt.LeftButton, Qt.ControlModifier);

            compare(ids(), [11, 12, 13, 14, 15, 16]);
            compare(TestServices.albumMoves().length, moves);
            verify(!TestServices.albumMedia.selecting);
        }

        // Smaller, with a hand to grab them
        function test_editModeShowsTilesCanBeMoved() {
            const tile = grid.itemAtIndex(2);
            compare(tile.inset, 0);
            compare(tile.cursorShape, Qt.ArrowCursor);

            editAction().trigger();

            tryVerify(() => tile.inset > 0);
            compare(tile.cursorShape, Qt.OpenHandCursor);
            pressAndMove(4, cellCenter(5));
            compare(tile.cursorShape, Qt.ClosedHandCursor);
            release();
            compare(tile.cursorShape, Qt.OpenHandCursor);

            TestServices.albumMedia.stopSelecting();

            tryCompare(tile, "inset", 0);
            compare(tile.cursorShape, Qt.ArrowCursor);
        }

        function test_theEditButtonSwitchesToSelecting() {
            verify(editAction().visible);

            editAction().trigger();
            mouseClick(grid.itemAtIndex(2));
            mouseClick(grid.itemAtIndex(3));

            compare(TestServices.albumMedia.selectedCount, 2);
            compare(openRequests.count, 0);
            verify(!editAction().visible);
        }

        // Beside the name, only in edit mode; the window asks for the new name.
        function test_editModeOffersRenameBesideTheName() {
            const button = findChild(window, "renameAlbumButton");
            const renames = createTemporaryObject(renameSpyComponent, root, {target: page});
            verify(!button.visible);
            verify(!page.actions.some(action => action.text.startsWith("Rename")));

            editAction().trigger();
            tryCompare(button, "visible", true);
            compare(button.display, Controls.AbstractButton.IconOnly);
            compare(button.Controls.ToolTip.text, "Rename Album…");
            mouseClick(button);

            compare(renames.count, 1);
            TestServices.albumMedia.stopSelecting();
            tryCompare(button, "visible", false);
        }

        function test_showsTheAlbumsDetails() {
            const details = findChild(page, "albumDetails");

            tryVerify(() => details.visible);
            compare(details.text, "6 photos · 14 Jul 2025");  // all taken on that day
        }

        function test_showsTheAlbumInItsOrder() {
            compare(page.title, "trip");
            compare(ids(), [11, 12, 13, 14, 15, 16]);
        }

        // While dragged, the tile is an empty place that takes the cell under the pointer; the server hears of it once
        // dropped.
        function test_aDragMakesRoomAndMovesOnDrop() {
            const moves = TestServices.albumMoves().length;
            editAction().trigger();

            pressAndMove(4, cellCenter(1));  // 15 to 12's cell

            compare(ids(), [11, 15, 12, 13, 14, 16]);
            verifyPlaceholders([1]);
            const stack = findChild(page, "dragStack");
            verify(stack.visible);
            const stackCorner = stack.mapToItem(grid, 0, 0);
            verify(stackCorner.x > pointer.x && stackCorner.y > pointer.y);  // beside the pointer, not under it
            verify(stack.width < grid.cellWidth / 2);
            verify(!findChild(page, "dragCount").visible);
            compare(findChild(page, "albumDetails").text, "Cancel");
            verify(findChild(page, "cancelMoveIcon").visible);
            compare(TestServices.albumMoves().length, moves);

            release();

            tryCompare(TestServices.albumMoves(), "length", moves + 1);
            const move = TestServices.albumMoves()[moves];
            compare(move.media_ids, [15]);
            compare(move.before_media_id, 12);
            verifyPlaceholders([]);
            verify(!findChild(page, "dragStack").visible);
            compare(findChild(page, "albumDetails").text, "6 photos · 14 Jul 2025");
            verify(!findChild(page, "cancelMoveIcon").visible);
        }

        // The others leave the grid while dragged; past the last tile is the end.
        function test_aSelectedTileTakesTheSelectionToTheEnd() {
            TestServices.albumMedia.toggleSelected(0);
            TestServices.albumMedia.toggleSelected(2);

            pressAndMove(0, cellCenter(7));

            compare(ids(), [12, 14, 15, 16, 11]);
            verifyPlaceholders([4]);
            tryCompare(findChild(page, "dragCount"), "visible", true);
            release();

            compare(ids(), [12, 14, 15, 16, 11, 13]);
            tryVerify(() => !TestServices.albumMedia.changingAlbum);
        }

        // Near the page's right edge they go to the pointer's left.
        function test_theMiniaturesStayInThePage() {
            editAction().trigger();
            pressAndMove(4, Qt.point(grid.width - 5, cellCenter(1).y));

            const stack = findChild(page, "dragStack");
            const stackInPage = stack.mapToItem(page, 0, 0);
            verify(stack.mapToItem(grid, 0, 0).x + stack.width < pointer.x);
            verify(stackInPage.x >= 0 && stackInPage.x + stack.width <= page.width);
            TestServices.albumMedia.cancelMove();
            release();
        }

        function test_escapeCancelsADrag() {
            const moves = TestServices.albumMoves().length;
            editAction().trigger();
            window.requestActivate();
            tryVerify(() => window.active);
            pressAndMove(4, cellCenter(1));

            keyClick(Qt.Key_Escape);

            compare(ids(), [11, 12, 13, 14, 15, 16]);
            verifyPlaceholders([]);
            verify(!findChild(page, "dragStack").visible);
            release();
            compare(ids(), [11, 12, 13, 14, 15, 16]);
            compare(TestServices.albumMoves().length, moves);
        }

        function test_aDropOnTheDetailsBarCancels() {
            const moves = TestServices.albumMoves().length;
            const details = findChild(page, "albumDetails");
            editAction().trigger();
            pressAndMove(4, cellCenter(1));

            moveTo(grid.mapFromItem(details, details.width / 2, details.height / 2));

            verify(page.overCancel);
            release();
            compare(ids(), [11, 12, 13, 14, 15, 16]);
            compare(TestServices.albumMoves().length, moves);
            verify(!page.overCancel);
        }

        function test_aClickStillOpensTheViewer() {
            const tile = grid.itemAtIndex(2);

            mouseClick(tile);

            compare(openRequests.count, 1);
            compare(openRequests.signalArguments[0][0], 2);
        }

        // As the library's, with Remove from Album; Download is for videos, Open Containing Folder for a server here
        function test_theTileMenuOffersTheLibrarysActions() {
            const tile = grid.itemAtIndex(0);
            mouseClick(tile, tile.width / 2, tile.height / 2, Qt.RightButton);
            tryVerify(() => findChild(page, "tileMenu")._desktopMenuItem?.opened === true);
            const menu = findChild(page, "tileMenu")._desktopMenuItem;
            const texts = [];
            for (let index = 0; index < menu.count; ++index) {
                if (menu.itemAt(index).visible && menu.itemAt(index).text) {
                    texts.push(menu.itemAt(index).text);
                }
            }

            compare(texts, ["Open", "Copy Image", "Remove from Album…", "Delete…"]);
        }

        function test_removingFromTheAlbumAsksFirst() {
            const tile = grid.itemAtIndex(1);
            mouseClick(tile, tile.width / 2, tile.height / 2, Qt.RightButton);
            tryVerify(() => findChild(page, "tileMenu")._desktopMenuItem?.opened === true);
            const menu = findChild(page, "tileMenu")._desktopMenuItem;
            let remove = null;
            for (let index = 0; index < menu.count; ++index) {
                remove = menu.itemAt(index).text === "Remove from Album…" ? menu.itemAt(index) : remove;
            }

            mouseClick(remove);

            const dialog = findChild(page, "removeDialog");
            tryCompare(dialog, "opened", true);
            compare(dialog.title, "Remove 1 File from “trip”?");
            dialog.customFooterActions[0].trigger();
            tryCompare(TestServices.albumMedia, "count", 5);
            compare(ids(), [11, 13, 14, 15, 16]);
        }
    }
}
