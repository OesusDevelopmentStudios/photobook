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

        // Laid out: a tab's place is known once it is beside the one before
        function shown(): LibraryTabsSettings {
            const settings = createTemporaryObject(settingsComponent, root);
            tryVerify(() => element(settings, tabs.count - 1)?.x > element(settings, 0).x);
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

        // In small steps, as a hand moves: a drag starts only after the pointer has moved a little. Measured from the
        // root, as the dragged tab moves with the pointer.
        function drag(item: Item, dx: real, dy: real) {
            const start = item.mapToItem(root, item.width / 2, item.height / 2);
            mousePress(root, start.x, start.y);
            for (let step = 1; step <= 10; ++step) {
                mouseMove(root, start.x + dx * step / 10, start.y + dy * step / 10);
            }
            mouseRelease(root, start.x + dx, start.y + dy);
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

        function test_dragsATabToAnotherPlace() {
            TestServices.addLibraryTab("Portraits");
            const settings = shown();
            mouseClick(element(settings, 2));
            const from = element(settings, 2);
            const to = element(settings, 0);

            drag(from, to.x - from.x, to.y - from.y);

            tryCompare(tabs, "count", 3);
            compare(names(), ["Portraits", "Library", "Albums"]);
            compare(settings.selectedRow, 0, "the selection goes with it");
            tryVerify(() => element(settings, 1)?.x > element(settings, 0).x, 5000, "laid out again");
            compare(element(settings, 0).shift, Qt.point(0, 0));
        }

        // Dropped where no tab is, it goes back.
        function test_putsBackATabDroppedElsewhere() {
            const settings = shown();
            const library = element(settings, 0);

            drag(library, 0, 150);

            compare(names(), ["Library", "Albums"]);
            compare(library.shift, Qt.point(0, 0), "back in its place");
        }
    }
}
