// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The tabs are Library and Albums at first.
Item {
    id: root

    width: 700
    height: 400

    TestCase {
        name: "LibraryTabsSettings"
        when: windowShown

        readonly property LibraryTabList tabs: TestServices.libraryView.tabs

        Component {
            id: settingsComponent

            LibraryTabsSettings {
                width: 600
                tabs: TestServices.libraryView.tabs
            }
        }

        // The tabs are remembered in the settings the tests share.
        function cleanup() {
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
            verify(!findChild(settings, "removeTab_0").visible, "the last media tab stays");
            verify(!findChild(settings, "removeTab_1").visible, "the Albums tab stays");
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
    }
}
