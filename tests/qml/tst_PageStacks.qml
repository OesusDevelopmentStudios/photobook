// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 800
    height: 600

    Component {
        id: plainPage

        Kirigami.Page {}
    }

    // Stands for the Settings page
    Component {
        id: settingsPage

        Kirigami.Page {
            objectName: "settings"

            property string category: "account"
        }
    }

    Kirigami.PageRow {
        id: stack

        anchors.fill: parent
        initialPage: plainPage
    }

    TestCase {
        name: "PageStacks"
        when: windowShown

        function init() {
            stack.pop(stack.items[0]);
        }

        function showSettings(): Kirigami.Page {
            return PageStacks.showPage(stack, settingsPage, page => page.objectName === "settings",
                                       {category: "library"});
        }

        function test_pushesThePageIfNoneIsOpen() {
            const shown = showSettings();

            compare(stack.depth, 2);
            verify(stack.currentItem === shown);
            compare(shown.category, "library");
        }

        function test_bringsBackTheOpenOne() {
            const open = stack.push(settingsPage);

            verify(showSettings() === open);

            compare(stack.depth, 2);
            compare(open.category, "library");
        }

        // E.g. About, opened from Settings
        function test_closesThePagesAboveTheOpenOne() {
            const open = stack.push(settingsPage);
            stack.push(plainPage);

            verify(showSettings() === open);

            compare(stack.depth, 2);
            verify(stack.currentItem === open);
        }

        // Kirigami keeps it, for going forward again.
        function test_aPageLeftWithBackIsNotOpen() {
            const left = stack.push(settingsPage);
            stack.goBack();
            compare(stack.currentIndex, 0);

            verify(PageStacks.returnToPage(stack, page => page.objectName === "settings") === null);
            const shown = showSettings();

            verify(shown !== left);
            compare(stack.depth, 2);
            verify(stack.currentItem === shown);
        }

        function test_returnsToAnOpenPageOnly() {
            const isSettings = page => page.objectName === "settings";
            const other = stack.push(plainPage);

            verify(PageStacks.returnToPage(stack, isSettings) === null);
            verify(stack.currentItem === other);

            const open = stack.push(settingsPage);
            stack.push(plainPage);

            verify(PageStacks.returnToPage(stack, isSettings) === open);
            verify(stack.currentItem === open);
            compare(open.category, "account");
        }
    }
}
