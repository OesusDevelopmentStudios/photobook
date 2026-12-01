// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook

// In a window's toolbar, as Main.qml puts it there
Item {
    id: root

    TestCase {
        id: testCase

        name: "DownloadIndicator"
        when: windowShown

        Component {
            id: windowComponent

            Kirigami.ApplicationWindow {
                id: window

                property int stops: 0

                visible: true
                width: 800
                height: 400
                pageStack.initialPage: Kirigami.Page {
                    title: "Library"
                    actions: [statusAction]
                }

                Kirigami.Action {
                    id: statusAction

                    icon.name: "download"
                    text: "Downloading: 1 of 5 done"
                    displayHint: Kirigami.DisplayHint.KeepVisible
                    displayComponent: DownloadIndicator {
                        objectName: "downloadIndicator"
                        action: statusAction
                        progress: 0.3
                        fileName: "walk.mp4"
                        filesDone: 1
                        filesInRun: 5
                        onStopRequested: ++window.stops
                    }
                }
            }
        }

        function shownIndicator(window: Kirigami.ApplicationWindow): Item {
            const indicator = findChild(window, "downloadIndicator");
            return indicator?.visible && indicator.width > 0 ? indicator : null;
        }

        function openedMenu(window: Kirigami.ApplicationWindow): Controls.Menu {
            tryVerify(() => shownIndicator(window) !== null);
            mouseClick(shownIndicator(window));
            const menu = findChild(shownIndicator(window), "downloadMenu");
            tryCompare(menu, "opened", true);
            return menu;
        }

        function test_namesTheFileOnItsWay() {
            const window = createTemporaryObject(windowComponent, root);

            const current = openedMenu(window).itemAt(0);  // the file, a separator, Stop Downloads

            compare(current.text, "walk.mp4, 2 of 5");
            verify(!current.enabled);  // a label, not a choice
        }

        function test_stopsTheDownloads() {
            const window = createTemporaryObject(windowComponent, root);
            const menu = openedMenu(window);

            const stop = menu.itemAt(2);
            compare(stop.text, "Stop Downloads");
            mouseClick(stop);

            compare(window.stops, 1);
            tryCompare(menu, "opened", false);
        }

        function test_ringFollowsTheProgress() {
            const window = createTemporaryObject(windowComponent, root);
            tryVerify(() => shownIndicator(window) !== null);

            fuzzyCompare(findChild(shownIndicator(window), "doneArc").sweepAngle, 108, 0.001);
        }
    }
}
