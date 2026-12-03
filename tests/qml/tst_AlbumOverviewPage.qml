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
            pageStack.initialPage: AlbumOverviewPage {
                album: TestServices.albumMedia
                libraryView: TestServices.libraryView
                connection: TestServices.deleterConnection
                imageActions: TestServices.imageActions
            }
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

        function initTestCase() {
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

        // From the middle of one tile to a point of another, in steps, as a hand would; in edit mode, the drop marker
        // shows meanwhile.
        function drag(fromRow: int, toRow: int, rightHalf: bool) {
            const from = grid.itemAtIndex(fromRow);
            const to = grid.itemAtIndex(toRow);
            const target = to.mapToItem(from, rightHalf ? to.width * 0.8 : to.width * 0.2, to.height / 2);
            mousePress(from, from.width / 2, from.height / 2);
            for (let step = 1; step <= 10; ++step) {
                mouseMove(from, from.width / 2 + (target.x - from.width / 2) * step / 10,
                          from.height / 2 + (target.y - from.height / 2) * step / 10);
            }

            compare(findChild(grid, "dropMarker").visible, TestServices.albumMedia.selecting);
            mouseRelease(from, target.x, target.y);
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

        // Outside edit mode a drag moves nothing, and a click opens.
        function test_onlyEditModeMovesAndSelects() {
            const moves = TestServices.albumMoves().length;

            drag(4, 1, false);
            mouseClick(grid.itemAtIndex(2), 10, 10, Qt.LeftButton, Qt.ControlModifier);

            compare(ids(), [11, 12, 13, 14, 15, 16]);
            compare(TestServices.albumMoves().length, moves);
            verify(!TestServices.albumMedia.selecting);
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

        function test_aDragMovesATileBeforeAnother() {
            const moves = TestServices.albumMoves().length;
            editAction().trigger();

            drag(4, 1, false);  // 15 before 12

            compare(ids(), [11, 15, 12, 13, 14, 16]);
            tryCompare(TestServices.albumMoves(), "length", moves + 1);
            const move = TestServices.albumMoves()[moves];
            compare(move.media_ids, [15]);
            compare(move.before_media_id, 12);
            verify(!findChild(grid, "dropMarker").visible);
        }

        function test_aSelectedTileTakesTheSelectionToTheEnd() {
            TestServices.albumMedia.toggleSelected(0);
            TestServices.albumMedia.toggleSelected(2);

            drag(0, 5, true);  // after the last one

            compare(ids(), [12, 14, 15, 16, 11, 13]);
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
