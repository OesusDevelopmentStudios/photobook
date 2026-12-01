// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The whole viewer page in a window, showing a local photo (TestServices' viewer), not logged in.
Item {
    id: root

    TestCase {
        id: testCase

        name: "ViewerPage"
        when: windowShown

        Component {
            id: windowComponent

            Kirigami.ApplicationWindow {
                visible: true
                width: 900
                height: 600
                pageStack.initialPage: ViewerPage {
                    viewer: TestServices.viewer
                    viewTransform: TestServices.viewTransform
                    navigator: TestServices.navigator
                    slideshow: TestServices.slideshow
                    connection: TestServices.connection
                    tagEditor: TestServices.tagEditor
                    tagPaneLayout: TestServices.tagPaneLayout
                    uploader: TestServices.uploader
                    imageActions: TestServices.imageActions
                    videoPlayer: TestServices.videoPlayer
                }
            }
        }

        // One window for all: a window destroyed while its toolbar still builds its buttons fills the log.
        property Kirigami.ApplicationWindow window: null

        function initTestCase() {
            window = windowComponent.createObject(root);
        }

        function cleanupTestCase() {
            window.destroy();
        }

        function cleanup() {
            // Gone, not only closed: a click while it fades out would only dismiss it.
            findChild(window, "mediaMenu")._desktopMenuItem?.close();
            tryVerify(() => !findChild(window, "mediaMenu")._desktopMenuItem?.visible);

            while (TestServices.viewTransform.rotationAngle !== 0) {
                TestServices.viewTransform.rotateClockwise();
            }
        }

        // The texts of the right-click menu's entries that show, in their order
        function rightClickMenu(): list<string> {
            const mediaArea = findChild(window, "mediaArea");
            tryVerify(() => mediaArea.width > 0);
            mouseClick(mediaArea, mediaArea.width / 2, mediaArea.height / 2, Qt.RightButton);
            // ConvergentContextMenu makes a new menu on each popup(); on a desktop it is this Menu.
            tryVerify(() => findChild(window, "mediaMenu")._desktopMenuItem?.opened === true);
            const menu = findChild(window, "mediaMenu")._desktopMenuItem;
            const texts = [];
            for (let index = 0; index < menu.count; ++index) {
                const item = menu.itemAt(index);
                if (item.visible && item.text) {
                    texts.push(item.text);
                }
            }

            return texts;
        }

        function test_rightClickShowsTheItemsActions() {
            compare(rightClickMenu(), ["Copy Image", "Open Containing Folder", "Rotate Left", "Rotate Right"]);
        }

        // As in the toolbar: only once the photo is turned
        function test_offersToSaveARotation() {
            TestServices.viewTransform.rotateClockwise();

            verify(rightClickMenu().includes("Save Rotation"));
        }
    }
}
