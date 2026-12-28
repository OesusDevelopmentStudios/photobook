// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

Item {
    id: root

    width: Kirigami.Units.gridUnit * 60
    height: 300

    // A sidebar and what is beside it, as on the pages
    Component {
        id: viewComponent

        Item {
            id: view

            property alias edge: sidebarEdge
            property alias sidebar: sidebarArea
            property int taps: 0

            width: Kirigami.Units.gridUnit * 50
            height: 200

            Item {
                id: sidebarArea

                width: sidebarEdge.shownWidth
                height: view.height
            }

            SidebarEdge {
                id: sidebarEdge

                anchors.left: sidebarArea.right
                height: view.height
                sidebarWidth: TestServices.librarySidebarWidth
                availableWidth: view.width
            }

            MouseArea {
                anchors.fill: parent
                anchors.leftMargin: sidebarArea.width + sidebarEdge.width
                onClicked: view.taps++
            }
        }
    }

    TestCase {
        name: "SidebarEdge"
        when: windowShown

        readonly property SidebarWidth sidebarWidth: TestServices.librarySidebarWidth
        readonly property real unit: Kirigami.Units.gridUnit

        function init() {
            sidebarWidth.reset();
        }

        function cleanupTestCase() {
            sidebarWidth.reset();
        }

        function shownView(properties: var): Item {
            const view = createTemporaryObject(viewComponent, root, properties);
            waitForRendering(view);
            return view;
        }

        // To the edge's new place, in steps as a hand would
        function drag(view: Item, distance: real) {
            const start = view.edge.x;
            mousePress(view, start, 100);
            for (let step = 1; step <= 4; ++step) {
                mouseMove(view, start + distance * step / 4, 100);
            }
        }

        function test_draggingResizesTheSidebar() {
            const view = shownView();
            compare(view.sidebar.width, unit * 14);

            drag(view, unit * 3);

            compare(view.sidebar.width, unit * 17);  // at once
            compare(sidebarWidth.width, 14);
            mouseRelease(view, view.edge.x, 100);
            compare(view.sidebar.width, unit * 17);
            compare(sidebarWidth.width, 17);
        }

        function test_staysWithinItsLimits() {
            const view = shownView();

            drag(view, unit * 30);
            compare(view.sidebar.width, unit * 20);  // 40% of 50
            mouseRelease(view, unit * 44, 100);
            compare(sidebarWidth.width, 20);

            drag(view, -unit * 19);
            compare(view.sidebar.width, unit * 10);
            mouseRelease(view, unit, 100);
            compare(sidebarWidth.width, 10);
        }

        // Past a limit, the way back begins where the pointer passes the edge again.
        function test_followsThePointerBackFromALimit() {
            const view = shownView();
            const start = view.edge.x;
            mousePress(view, start, 100);
            mouseMove(view, start + unit * 20, 100);
            compare(view.sidebar.width, unit * 20);

            mouseMove(view, start + unit * 2, 100);

            compare(view.sidebar.width, unit * 16);
            mouseMove(view, start, 100);
            compare(view.sidebar.width, unit * 14);  // where it began
            mouseRelease(view, start, 100);
            compare(sidebarWidth.width, 14);
        }

        function test_aSmallWindowKeepsTheChosenWidthForLater() {
            sidebarWidth.width = 18;
            const view = shownView();
            compare(view.sidebar.width, unit * 18);

            view.width = unit * 40;
            compare(view.sidebar.width, unit * 16);
            // No drag to a side
            mousePress(view, view.edge.x, 100);
            mouseMove(view, view.edge.x, 110);
            mouseRelease(view, view.edge.x, 110);
            compare(sidebarWidth.width, 18);

            view.width = unit * 20;
            compare(view.sidebar.width, unit * 10);  // the minimum comes first

            view.width = unit * 50;
            compare(view.sidebar.width, unit * 18);
        }

        function test_aDoubleClickResetsTheWidth() {
            sidebarWidth.width = 18;
            const view = shownView();

            mouseDoubleClickSequence(view, view.edge.x, 100);

            compare(sidebarWidth.width, 14);
            compare(view.sidebar.width, unit * 14);
        }

        // The pointer may move a little before the button is up.
        function test_aShakyDoubleClickResetsTheWidthToo() {
            sidebarWidth.width = 18;
            const view = shownView();
            const start = view.edge.x;
            mousePress(view, start, 100);
            findChild(view.edge, "sidebarEdge").doubleClicked(null);  // as Qt does within the second press
            compare(view.sidebar.width, unit * 14);

            mouseMove(view, start + 2, 100);
            mouseRelease(view, start + 2, 100);

            compare(sidebarWidth.width, 14);
        }

        function test_canBeGrabbedBesideTheLine() {
            const view = shownView();
            const right = view.edge.x + view.edge.width;

            mouseClick(view, right + Kirigami.Units.largeSpacing - 1, 100);
            compare(view.taps, 0);

            mouseClick(view, right + Kirigami.Units.largeSpacing + 1, 100);
            compare(view.taps, 1);
        }

        function test_showsItCanBeDragged() {
            const view = shownView();
            compare(findChild(view.edge, "sidebarEdge").cursorShape, Qt.SplitHCursor);
        }
    }
}
