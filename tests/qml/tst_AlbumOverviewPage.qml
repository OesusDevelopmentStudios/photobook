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
            width: 1150  // with the sidebar
            height: 600
            pageStack.initialPage: pageComponent  // made by the page stack, as the app's pages are
        }
    }

    // Made by the page stack from a component, as the app's pages are: such a page has no window while it is made.
    Component {
        id: pageComponent

        AlbumOverviewPage {
            album: TestServices.albumMedia
            albumEditor: TestServices.albumEditor
            tagPaneLayout: TestServices.tagPaneLayout
            tagPaneWidth: TestServices.tagPaneWidth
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

        readonly property AlbumEditor editor: TestServices.albumEditor

        SignalSpy {
            id: leaveRequests

            signalName: "leaveRequested"
        }

        SignalSpy {
            id: openRequests

            signalName: "mediaOpenRequested"
        }

        SignalSpy {
            id: searchRequests

            signalName: "albumSearchRequested"
        }

        function initTestCase() {
            tryVerify(() => TestServices.deleterConnection.mayDeleteMedia);
            window = windowComponent.createObject(root);
            openRequests.target = page;
            leaveRequests.target = page;
            searchRequests.target = page;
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
            leaveRequests.clear();
            tryVerify(() => editor.canEdit);
        }

        function cleanup() {
            editor.cancel();
            TestServices.tagPaneLayout.open = true;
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

        function action(text: string): Kirigami.Action {
            return page.actions.find(action => action.text === text);
        }

        function editAction(): Kirigami.Action {
            return action("Edit");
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

        // Until anything is done: scrolling still leaves it, to look around.
        function test_theHighlightGoesWithTheNextClickOrEdit() {
            const highlight = () => {
                page.highlightMediaId = 15;
                tryVerify(() => grid.itemAtIndex(4).highlighted);
            };
            highlight();
            mouseWheel(grid, 50, 50, 0, -120);
            verify(grid.itemAtIndex(4).highlighted);

            const clicks = [
                () => mouseClick(grid.itemAtIndex(1)),  // another photo
                () => mouseClick(grid, 50, grid.height - 60),  // beside them
                () => mouseClick(part("heading_meta")),
                () => editAction().trigger(),
            ];
            for (const click of clicks) {
                highlight();
                click();
                compare(page.highlightMediaId, -1, "after click " + clicks.indexOf(click));
                verify(!grid.itemAtIndex(4).highlighted);
            }
            mouseClick(part("heading_meta"));  // unfolded again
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

        function part(name: string): Item {
            return findChild(findChild(page, "albumSidebar"), name);
        }

        // In the title's place
        function nameField(): Item {
            return findChild(window, "albumNameField");
        }

        function editAlbum() {
            editAction().trigger();
            tryCompare(editor, "editing", true);
            tryVerify(() => nameField().visible);
        }

        function type(field: Item, text: string) {
            field.forceActiveFocus();
            field.selectAll();
            for (const key of text) {
                keyClick(key);
            }
        }

        function test_theSidebarShowsTheAlbum() {
            compare(page.title, "Our Trip");
            tryVerify(() => part("tag_album:trip")?.visible ?? false);
            compare(part("heading_album").text, "Album tag");  // the photos' tag, not the album
            compare(part("tag_rating:public").text, "public");
            verify(part("automatic_rating:public").visible);  // that of its media
            verify(part("tag_category:comic").visible && part("tag_meta:2015").visible);
            verify(!part("editTags").visible);
        }

        // The albums with it, as the album search reads them: "general:" stays, as a plain word also finds names. The
        // album's own tag is no link: that is itself.
        function test_aClickOnATagSearchesTheAlbums() {
            tryVerify(() => part("tag_category:comic")?.visible ?? false);
            searchRequests.clear();

            mouseClick(part("tag_category:comic"));
            mouseClick(part("tag_general:sunny"));
            mouseClick(part("tag_album:trip"));
            mouseClick(part("tag_rating:public"));

            compare(searchRequests.count, 3);
            compare(searchRequests.signalArguments[0][0], "category:comic");
            compare(searchRequests.signalArguments[1][0], "general:sunny");
            compare(searchRequests.signalArguments[2][0], "rating:public");
        }

        // In the bar at the bottom, as in the viewer's footer
        function test_theTagsButtonShowsAndHidesTheSidebar() {
            const sidebar = findChild(page, "albumSidebar");
            const button = findChild(page, "albumTagsToggle");
            verify(sidebar.visible && button.checked);
            verify(grid.x >= sidebar.width);  // beside the tiles, not over them

            mouseClick(button);

            verify(!TestServices.tagPaneLayout.open);
            verify(!sidebar.visible);
            compare(grid.x, 0);
            editAlbum();
            verify(sidebar.visible);  // the tags are edited there
            verify(!button.enabled);
        }

        function test_editsTheAlbum() {
            const changes = TestServices.albumChanges().length;
            editAlbum();
            verify(TestServices.albumMedia.selecting);  // one mode for the album and its photos
            const rating = part("valueBox_rating");
            tryCompare(rating, "count", 3);
            compare(rating.currentText, "Automatic");
            compare(nameField().text, "Our Trip");
            compare(part("albumTagField").text, "trip");
            verify(action("Done").visible && !action("Cancel").visible);

            type(nameField(), "our journey");
            rating.currentIndex = 2;
            rating.activated(2);
            compare(rating.currentText, "private");
            action("Save").trigger();

            tryCompare(editor, "editing", false);
            verify(!TestServices.albumMedia.selecting);
            const sent = TestServices.albumChanges()[changes];
            compare(sent.name, "our journey");
            compare(sent.rating, "private");
            verify(sent.tag === undefined);
            compare(page.title, "our journey");
            tryVerify(() => part("tag_rating:private")?.visible ?? false);
            verify(!part("automatic_rating:private").visible);  // chosen
        }

        // E.g. after photos were only moved: nothing of the album to save
        function test_doneEndsEditing() {
            const changes = TestServices.albumChanges().length;
            editAlbum();

            action("Done").trigger();

            verify(!editor.editing && !TestServices.albumMedia.selecting);
            compare(TestServices.albumChanges().length, changes);
        }

        function test_enterSavesAndARefusedTagStaysTyped() {
            editAlbum();
            const field = part("albumTagField");
            type(field, "garden");

            keyClick(Qt.Key_Return);

            tryCompare(editor, "errorMessage", "There is an album called “garden” already.");
            verify(editor.editing && TestServices.albumMedia.selecting);
            compare(field.text, "garden");
        }

        function test_cancelPutsTheFieldsBack() {
            editAlbum();
            type(nameField(), "x");
            action("Cancel").trigger();
            verify(!editor.editing && !TestServices.albumMedia.selecting);

            editAlbum();

            compare(nameField().text, "Our Trip");
        }

        // Back: the window asks first about unsaved changes.
        function test_leavingWithUnsavedChangesAsks() {
            const back = {accepted: false};
            page.backRequested(back);
            verify(!back.accepted);
            compare(leaveRequests.count, 0);
            editAlbum();
            type(nameField(), "x");

            page.backRequested(back);

            verify(back.accepted);
            compare(leaveRequests.count, 1);
        }

        function test_showsTheAlbumsDetails() {
            const details = findChild(page, "albumDetails");

            tryVerify(() => details.visible);
            compare(details.text, "6 photos · 14 Jul 2025");  // all taken on that day
        }

        function test_showsTheTagAsItsChipDoes() {
            TestServices.openSampleAlbum("vacation_2015");  // not loaded yet

            compare(page.title, "vacation 2015");
        }

        function test_showsTheAlbumInItsOrder() {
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

        // The server refuses more than 1,000 at once.
        function test_offersNoChangeOfTooMany() {
            const album = TestServices.albumMedia;
            TestServices.openSampleAlbum("crowd");
            tryCompare(album, "count", 1001);
            album.toggleSelected(0);
            album.selectRange(1000, false);
            compare(album.selectedCount, 1001);
            tryVerify(() => grid.itemAtIndex(1) !== null);
            const tile = grid.itemAtIndex(1);

            mouseClick(tile, tile.width / 2, tile.height / 2, Qt.RightButton);

            tryVerify(() => findChild(page, "tileMenu")._desktopMenuItem?.opened === true);
            const menu = findChild(page, "tileMenu")._desktopMenuItem;
            const usable = () => {
                const texts = [];
                for (let index = 0; index < menu.count; ++index) {
                    if (menu.itemAt(index).visible && menu.itemAt(index).enabled && menu.itemAt(index).text) {
                        texts.push(menu.itemAt(index).text);
                    }
                }

                return texts;
            };
            const reason = () => {
                for (let index = 0; index < menu.count; ++index) {
                    if (menu.itemAt(index).visible && menu.itemAt(index).text === "At most 1,000 files at once") {
                        return true;
                    }
                }

                return false;
            };
            compare(usable(), ["Copy Image"]);  // of the clicked one
            verify(reason());
            verify(!action("Remove from Album").enabled);

            album.toggleSelected(1000);
            compare(usable().length, 4);  // Link, Remove and Delete too
            verify(!reason());
            verify(action("Remove from Album").enabled);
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
            compare(dialog.title, "Remove 1 File from “Our Trip”?");
            dialog.customFooterActions[0].trigger();
            tryCompare(TestServices.albumMedia, "count", 5);
            compare(ids(), [11, 13, 14, 15, 16]);
        }
    }
}
