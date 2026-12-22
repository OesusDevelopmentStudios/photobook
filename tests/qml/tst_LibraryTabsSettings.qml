// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The tabs are Library and Albums at first. The server finds 12 photos and videos for any query, and refuses one with
// the namespace "weather", which it does not have.
Item {
    id: root

    width: 700
    height: 600

    TestCase {
        name: "LibraryTabsSettings"
        when: windowShown

        readonly property LibraryTabList tabs: TestServices.libraryView.tabs

        Component {
            id: settingsComponent

            LibraryTabsSettings {
                width: 600
                tabs: TestServices.libraryView.tabs
                searchSuggestions: TestServices.tabQuerySuggestions
                albumSearchSuggestions: TestServices.albumSearchSuggestions
                queryCheck: TestServices.tabQueryCheck
            }
        }

        function initTestCase() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
        }

        // The tabs are remembered in the settings the tests share.
        function cleanup() {
            TestServices.releaseAccountAnswers();
            TestServices.tabQueryCheck.clear();
            TestServices.resetLibraryTabs();
        }

        // Laid out, and settled: the tabs grow a little once their icons are loaded, so the last one's place is known
        // when it stays the same from one look to the next.
        function shown(): LibraryTabsSettings {
            const settings = createTemporaryObject(settingsComponent, root);
            let lastX = -1;
            tryVerify(() => {
                const x = element(settings, tabs.count - 1)?.x ?? -1;
                const settled = x > element(settings, 0).x && x === lastX;
                lastX = x;
                return settled;
            });
            return settings;
        }

        function element(settings: Item, row: int): Item {
            return findChild(settings, "tabElement_" + row);
        }

        function names(): list<string> {
            const found = [];
            for (let row = 0; row < tabs.count; ++row) {
                found.push(tabs.tabAt(row).name);
            }
            return found;
        }

        // Pressed on a tab and moved in small steps onto another, by default to its left quarter, as a hand moves: a drag
        // starts only after the pointer has moved a little, and the tabs slide aside meanwhile. Measured from the root,
        // as the tabs move. Not released: returns where the pointer is.
        function dragOnto(item: Item, target: Item, across = 0.25, down = 0.5): point {
            const start = item.mapToItem(root, item.width / 2, item.height / 2);
            const end = target.mapToItem(root, target.width * across, target.height * down);
            mousePress(root, start.x, start.y);
            for (let step = 1; step <= 10; ++step) {
                mouseMove(root, start.x + (end.x - start.x) * step / 10, start.y + (end.y - start.y) * step / 10);
                wait(30);
            }
            return end;
        }

        function type(text: string) {
            for (const character of text) {
                keyClick(character);
            }
        }

        // In place of what the field holds
        function typeInto(field: Item, text: string) {
            field.forceActiveFocus();
            field.selectAll();
            type(text);
        }

        function confirmRemoval(settings: Item) {
            const dialog = findChild(settings, "removeTabDialog");
            tryCompare(dialog, "opened", true);
            dialog.customFooterActions[0].trigger();
            tryCompare(dialog, "opened", false);
        }

        function test_showsTheTabsInTheirOrder() {
            const settings = shown();

            compare(element(settings, 0).name, "Library");
            compare(element(settings, 1).name, "Albums");
            compare(findChild(settings, "tabIcon_0").source, "folder-pictures");  // their kinds'
            compare(findChild(settings, "tabIcon_1").source, "folder-symbolic");
            verify(!findChild(settings, "removeTab_0").visible, "the last media tab stays");
            verify(!findChild(settings, "removeTab_1").visible, "the last album tab stays");
        }

        function test_addsATabAndSelectsIt() {
            const settings = shown();

            mouseClick(findChild(settings, "addTab"));

            compare(names(), ["Library", "Albums", "New Tab"]);
            compare(settings.selectedRow, 2);
            tryVerify(() => element(settings, 2)?.selected === true);
            verify(findChild(settings, "removeTab_0").visible && findChild(settings, "removeTab_2").visible);
            verify(!findChild(settings, "removeTab_1").visible);
        }

        function test_removesATabAfterAsking() {
            TestServices.addLibraryTab("Portraits");
            const settings = shown();
            const dialog = findChild(settings, "removeTabDialog");

            mouseClick(findChild(settings, "removeTab_2"));
            tryCompare(dialog, "opened", true);
            verify(dialog.subtitle.includes("Portraits"), dialog.subtitle);
            dialog.reject();
            tryCompare(dialog, "visible", false);  // closing, it would take the next click
            compare(tabs.count, 3, "kept");

            mouseClick(findChild(settings, "removeTab_2"));
            confirmRemoval(settings);

            compare(names(), ["Library", "Albums"]);
        }

        // Delete removes the selected tab, also after asking; never one that stays
        function test_deletesTheSelectedTabAfterAsking() {
            TestServices.addLibraryTab("Portraits");
            const settings = shown();

            mouseClick(element(settings, 1));
            keyClick(Qt.Key_Delete);
            verify(!findChild(settings, "removeTabDialog").opened, "not the Albums tab");

            mouseClick(element(settings, 2));
            compare(settings.selectedRow, 2);
            keyClick(Qt.Key_Delete);
            confirmRemoval(settings);

            compare(names(), ["Library", "Albums"]);
            compare(settings.selectedRow, 1);  // the last one left
        }

        // The others make room while it moves; it lands there when dropped, with the selection.
        function test_dragsATabToAnotherPlace() {
            TestServices.addLibraryTab("Portraits");
            const settings = shown();
            mouseClick(element(settings, 2));
            const end = dragOnto(element(settings, 2), element(settings, 0));

            compare(names(), ["Portraits", "Library", "Albums"], "moved out of the way");
            verify(findChild(settings, "draggedTab").visible);
            verify(element(settings, 0).dragged && element(settings, 0).opacity < 1);
            mouseRelease(root, end.x, end.y);

            compare(names(), ["Portraits", "Library", "Albums"]);
            compare(tabs.movingRow, -1);
            compare(settings.selectedRow, 0, "the selection goes with it");
            verify(!findChild(settings, "draggedTab").visible);
        }

        // A hand drifts: a little below the row still counts.
        function test_placesATabDroppedJustOffTheRow() {
            TestServices.addLibraryTab("Portraits");
            const settings = shown();

            const end = dragOnto(element(settings, 2), element(settings, 0), 0.25, 1.6);
            mouseRelease(root, end.x, end.y);

            compare(names(), ["Portraits", "Library", "Albums"]);
        }

        // Over the near half of a wider tab it stays: past it, the two would swap back and forth.
        function test_waitsForTheFarHalfOfATab() {
            TestServices.addLibraryTab("Portraits");
            const settings = shown();

            const end = dragOnto(element(settings, 2), element(settings, 1), 0.75);
            compare(names(), ["Library", "Albums", "Portraits"]);
            mouseRelease(root, end.x, end.y);

            compare(tabs.movingRow, -1);
        }

        function test_escapePutsTheTabBack() {
            TestServices.addLibraryTab("Portraits");
            const settings = shown();
            mouseClick(element(settings, 2));
            const end = dragOnto(element(settings, 2), element(settings, 0));
            compare(names(), ["Portraits", "Library", "Albums"]);
            keyClick(Qt.Key_Escape);
            mouseRelease(root, end.x, end.y);

            compare(names(), ["Library", "Albums", "Portraits"]);
            compare(settings.selectedRow, 2);
            compare(tabs.movingRow, -1);
        }

        // Under the tabs: the selected one's name and query, and what it holds
        function test_showsWhatTheSelectedTabHolds() {
            const settings = shown();

            compare(findChild(settings, "tabNameField").text, "Library");
            verify(findChild(settings, "tabQuerySettings").visible);
            compare(findChild(settings, "tabQueryField").helpText, "Help");
            tryCompare(findChild(settings, "tabMediaCount"), "text", "12 photos and videos");
        }

        // Over the albums' own tags, counted in albums, without the media search's help
        function test_anAlbumTabHasAFilterOfAlbums() {
            const settings = shown();
            mouseClick(element(settings, 1));
            const queryField = findChild(settings, "tabQueryField");

            compare(findChild(settings, "tabKindBox").currentIndex, 1);
            verify(findChild(settings, "tabQuerySettings").visible);
            compare(queryField.searchSuggestions, TestServices.albumSearchSuggestions);
            verify(!queryField.offersHelp);
            tryCompare(findChild(settings, "tabMediaCount"), "text", "2 albums");
            typeInto(queryField, "garden");
            keyClick(Qt.Key_Return);

            tryCompare(findChild(settings, "tabMediaCount"), "text", "1 album");
            compare(tabs.tabAt(1).query, "garden");
        }

        // Only while another tab of its kind stays; whether a tab may go follows.
        function test_changesATabsKind() {
            tabs.addMediaTab("Comics", "");
            const settings = shown();
            const kindBox = findChild(settings, "tabKindBox");
            verify(!findChild(settings, "removeTab_1").visible, "the last album tab");
            mouseClick(element(settings, 2));
            verify(kindBox.enabled);

            kindBox.currentIndex = 1;
            kindBox.activated(1);

            compare(tabs.tabAt(2).kind, LibraryTabList.Kind.Albums);
            tryCompare(findChild(settings, "tabMediaCount"), "text", "2 albums");
            verify(findChild(settings, "removeTab_1").visible, "another album tab now");
            verify(!findChild(settings, "removeTab_0").visible, "the last media tab now");
            mouseClick(element(settings, 0));
            verify(!kindBox.enabled);
            compare(kindBox.currentIndex, 0);
        }

        function test_keepsTheNameWhenItIsEmptied() {
            const settings = shown();
            const nameField = findChild(settings, "tabNameField");

            typeInto(nameField, " ");
            keyClick(Qt.Key_Return);

            compare(names(), ["Library", "Albums"]);
            compare(nameField.text, "Library");
        }

        // A name typed is the tab's that was selected while it was typed
        function test_aNameGoesWithItsTab() {
            const settings = shown();

            typeInto(findChild(settings, "tabNameField"), "Everything");
            mouseClick(element(settings, 1));

            compare(names(), ["Everything", "Albums"]);
            compare(findChild(settings, "tabNameField").text, "Albums");
        }

        function test_keepsAQueryTheServerTakes() {
            const settings = shown();

            typeInto(findChild(settings, "tabQueryField"), "category:photo -rating:private");
            keyClick(Qt.Key_Return);

            tryVerify(() => tabs.tabAt(0).query === "category:photo -rating:private");
            tryCompare(findChild(settings, "tabMediaCount"), "text", "12 photos and videos");
            verify(!findChild(settings, "tabQueryError").visible);
        }

        // Refused: the query stays as it was, and the field as typed, to be put right
        function test_keepsNoQueryTheServerRefuses() {
            const settings = shown();
            const queryField = findChild(settings, "tabQueryField");

            typeInto(queryField, "weather:rain");
            keyClick(Qt.Key_Return);

            const error = findChild(settings, "tabQueryError");
            tryCompare(error, "visible", true);
            verify(error.text.includes("There is no namespace weather."), error.text);
            compare(tabs.tabAt(0).query, "");
            compare(queryField.text, "weather:rain");
            compare(findChild(settings, "tabMediaCount").text, "");
        }

        function test_checksTheQueryWhenTheFieldIsLeft() {
            const settings = shown();

            typeInto(findChild(settings, "tabQueryField"), "beach");
            findChild(settings, "tabNameField").forceActiveFocus();

            tryVerify(() => tabs.tabAt(0).query === "beach");
        }

        // Checked and kept for the tab it was typed for; the next one's own query shows.
        function test_aQueryGoesWithItsTab() {
            TestServices.addLibraryTab("Portraits");
            const settings = shown();

            typeInto(findChild(settings, "tabQueryField"), "beach");
            mouseClick(element(settings, 2));

            tryVerify(() => tabs.tabAt(0).query === "beach");
            compare(tabs.tabAt(2).query, "");
            compare(findChild(settings, "tabQueryField").text, "");
            tryCompare(findChild(settings, "tabMediaCount"), "text", "12 photos and videos");
        }

        // The answer came after another tab was selected: the message says whose query was refused.
        function test_saysWhoseQueryWasRefused() {
            TestServices.addLibraryTab("Portraits");
            const settings = shown();
            typeInto(findChild(settings, "tabQueryField"), "weather:rain");

            TestServices.holdAccountAnswers();
            mouseClick(element(settings, 2));
            TestServices.releaseAccountAnswers();

            const error = findChild(settings, "tabQueryError");
            tryCompare(error, "visible", true);
            verify(error.text.includes("“Library”") && error.text.includes("There is no namespace weather."),
                   error.text);
            compare(tabs.tabAt(0).query, "");
            compare(findChild(settings, "tabNameField").text, "Portraits");
        }

        // A hand over a tab, closed while one is dragged; none over its ×
        function test_showsAHandToGrabATab() {
            TestServices.addLibraryTab("Portraits");
            const settings = shown();
            const hover = element(settings, 2);

            compare(hover.cursorShape, Qt.OpenHandCursor);
            const end = dragOnto(element(settings, 2), element(settings, 0));
            compare(hover.cursorShape, Qt.ClosedHandCursor);
            mouseRelease(root, end.x, end.y);
            compare(hover.cursorShape, Qt.OpenHandCursor);
        }

        // Taking it only completes the text, and the field keeps the focus: nothing is checked half typed.
        function test_aSuggestionClickedIsNotCheckedYet() {
            const settings = shown();
            const queryField = findChild(settings, "tabQueryField");
            tryCompare(findChild(settings, "tabMediaCount"), "text", "12 photos and videos");

            typeInto(queryField, "sample");
            const list = findChild(queryField, "searchSuggestionList");
            tryVerify(() => list.count === 1 && list.itemAtIndex(0) !== null);
            mouseClick(list.itemAtIndex(0));

            tryCompare(queryField, "text", "character:sample_hero ");
            verify(queryField.activeFocus);
            compare(tabs.tabAt(0).query, "");
            keyClick(Qt.Key_Return);
            tryVerify(() => tabs.tabAt(0).query === "character:sample_hero");
        }
    }
}
