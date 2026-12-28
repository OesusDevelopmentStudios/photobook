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

        // The tabs are remembered in the settings the tests share.
        function cleanup() {
            TestServices.resetLibraryTabs();
        }

        // Too little room for the tabs: the current one's name, which drops down a list of all of them
        function test_offersADropDownWhenTheTabsDoNotFit() {
            const tabs = createTemporaryObject(tabsComponent, root, {width: 100});
            const dropDown = findChild(tabs, "tabDropDown");
            verify(dropDown.visible && dropDown.currentText === "Library");
            verify(!findChild(tabs, "tab_0").enabled);

            mouseClick(dropDown);
            tryVerify(() => dropDown.popup.opened);
            const list = dropDown.popup.contentItem;
            compare(list.count, 2);
            tryVerify(() => list.itemAtIndex(1) !== null);
            mouseClick(list.itemAtIndex(1));

            compare(TestServices.libraryView.tabs.current, 1);
            compare(dropDown.currentText, "Albums");
            tryVerify(() => !dropDown.popup.visible);
        }

        // One per tab of the list, by its name
        function test_showsTheTabsWhenTheyFit() {
            const tabs = createTemporaryObject(tabsComponent, root);

            verify(!findChild(tabs, "tabDropDown").visible);
            verify(findChild(tabs, "tab_0").enabled);
            compare(findChild(tabs, "tab_0").text, "Library");
            compare(findChild(tabs, "tab_1").text, "Albums");
            compare(findChild(tabs, "tab_2"), null);
            compare(findChild(tabs, "tab_0").icon.name, "folder-pictures");  // their kinds'
            compare(findChild(tabs, "tab_1").icon.name, "folder-symbolic");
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

        // E.g. when the toolbar's buttons leave the header less room
        function test_staysInTheMiddleWhenItsRoomChanges() {
            const tabs = createTemporaryObject(tabsComponent, root);
            const library = findChild(tabs, "tab_0");
            const before = library.mapToItem(root, 0, 0).x;

            tabs.x += 40;
            tabs.width -= 40;

            fuzzyCompare(library.mapToItem(root, 0, 0).x, before, 1);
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
