// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// A page 900 wide whose header leaves the tabs the room from 60 to 760, off the page's middle.
Item {
    id: root

    width: 900
    height: 200

    TestCase {
        id: testCase

        name: "LibraryTabs"
        when: windowShown

        Component {
            id: tabsComponent

            LibraryTabs {
                x: 60
                width: 700
                height: 40
                libraryView: TestServices.libraryView
                centreOf: root
            }
        }

        // The current tab is remembered in the settings the tests share.
        function cleanup() {
            TestServices.libraryView.tabs.current = 0;
        }

        // One per tab of the list, by its name
        function test_showsTheTabsOfTheList() {
            const tabs = createTemporaryObject(tabsComponent, root);

            compare(findChild(tabs, "tab_0").text, "Library");
            compare(findChild(tabs, "tab_1").text, "Albums");
            compare(findChild(tabs, "tab_2"), null);
        }

        function test_switchesTheTab() {
            const tabs = createTemporaryObject(tabsComponent, root);
            const library = findChild(tabs, "tab_0");
            const albums = findChild(tabs, "tab_1");
            verify(library.current && !albums.current);

            mouseClick(albums);

            compare(TestServices.libraryView.tabs.current, 1);
            compare(TestServices.libraryView.tabs.currentKind, LibraryTabList.Kind.Albums);
            verify(albums.current && !library.current);
        }

        // In the middle of the page, as the web admin's, not of the room the header leaves
        function test_sitsInTheMiddleOfThePage() {
            const tabs = createTemporaryObject(tabsComponent, root);
            const library = findChild(tabs, "tab_0");
            const albums = findChild(tabs, "tab_1");

            const left = library.mapToItem(root, 0, 0).x;
            const right = albums.mapToItem(root, albums.width, 0).x;
            fuzzyCompare((left + right) / 2, root.width / 2, 1);
        }

        // Without room for that, they stay inside the header's room.
        function test_staysInItsRoom() {
            const tabs = createTemporaryObject(tabsComponent, root, {x: 600, width: 250});
            const albums = findChild(tabs, "tab_1");

            tryVerify(() => albums.mapToItem(root, albums.width, 0).x <= 850 + 0.5);
            verify(findChild(tabs, "tab_0").mapToItem(root, 0, 0).x >= 600 - 0.5);
        }
    }
}
