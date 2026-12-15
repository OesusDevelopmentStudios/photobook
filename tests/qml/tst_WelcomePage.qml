// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The welcome page in a window, as the app shows it: the first page, so without Back.
Item {
    id: root

    Component {
        id: windowComponent

        Kirigami.ApplicationWindow {
            visible: true
            width: 900
            height: 600
            pageStack.columnView.columnResizeMode: Kirigami.ColumnView.SingleColumn
            pageStack.initialPage: welcomePage

            Component {
                id: welcomePage

                WelcomePage {
                    connection: TestServices.connection
                }
            }
        }
    }

    // As the window's upload and download status: shown only while one runs
    Kirigami.Action {
        id: transferStatus

        text: "Uploading"
        visible: false
    }

    TestCase {
        name: "WelcomePage"
        when: windowShown

        property Kirigami.ApplicationWindow window: null

        function initTestCase() {
            failOnWarning(/Binding loop/);
            window = windowComponent.createObject(root);
        }

        function cleanupTestCase() {
            window.destroy();
        }

        // Its only content would be the title "Welcome"
        function test_hasNoTopBar() {
            const page = window.pageStack.currentItem;
            tryVerify(() => page instanceof WelcomePage);

            compare(page.globalToolBarStyle, Kirigami.ApplicationHeaderStyle.None);
            verify(!page.globalToolBarItem?.visible);
        }

        // A running upload or download keeps its status, and Stop, in view.
        function test_showsTheBarWhileATransferRuns() {
            const page = window.pageStack.currentItem;
            page.actions.push(transferStatus);

            transferStatus.visible = true;
            compare(page.globalToolBarStyle, Kirigami.ApplicationHeaderStyle.ToolBar);
            tryVerify(() => page.globalToolBarItem?.visible === true);

            transferStatus.visible = false;
            compare(page.globalToolBarStyle, Kirigami.ApplicationHeaderStyle.None);
            tryVerify(() => !page.globalToolBarItem?.visible);
        }
    }
}
