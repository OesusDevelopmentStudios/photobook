// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

Item {
    id: root

    width: 800
    height: 400

    TestCase {
        id: testCase

        name: "MediaDetailsZone"
        when: windowShown

        Component {
            id: zoneComponent

            MediaDetailsZone {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                viewer: TestServices.viewer
                tagEditor: TestServices.tagEditor
                availableHeight: root.height
            }
        }

        // A library photo, so the footer has the tag pane's button
        Component {
            id: libraryZoneComponent

            MediaDetailsZone {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                viewer: TestServices.viewer
                tagEditor: TestServices.paneTagEditor
                tagPaneLayout: TestServices.tagPaneLayout
                availableHeight: root.height
            }
        }

        // A bar of controls, e.g. a video's, above the details
        Component {
            id: controlsZoneComponent

            MediaDetailsZone {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                viewer: TestServices.viewer
                tagEditor: TestServices.tagEditor
                availableHeight: root.height
                controls: Rectangle {
                    implicitHeight: 30
                }
            }
        }

        function initTestCase() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
            TestServices.showSamplePhoto();
        }

        function cleanup() {
            TestServices.tagPaneLayout.open = true;
            TestServices.viewer.openFile("/photos/beach.jpg");
        }

        function shownZone(component = zoneComponent): MediaDetailsZone {
            const zone = createTemporaryObject(component, root);
            mouseMove(root, root.width / 2, 10);  // over the image
            verify(!zone.footer.shown);
            mouseMove(root, root.width / 2, zone.y + 5);  // in the zone, above the footer
            tryCompare(zone.footer, "reveal", 1);
            return zone;
        }

        // Checks the behaviour, not one cause: a footer lying on the zone as a sibling makes the details flicker here,
        // but the footer's buttons change how Qt hands out the hover, so that alone may not show it.
        function test_staysWhileThePointerIsOnTheFooter() {
            const zone = shownZone();

            mouseMove(root, root.width / 2, root.height - 5);  // on the footer
            let hidden = 0;
            for (let sample = 0; sample < 30; ++sample) {
                wait(20);
                if (!zone.footer.shown) {
                    ++hidden;
                }
            }

            compare(hidden, 0, "the footer hid while the pointer was on it");
        }

        function test_bringsControlsAboveTheDetails() {
            const zone = shownZone(controlsZoneComponent);

            const bar = zone.controlsBar;
            verify(bar.visible);
            const barBottom = bar.mapToItem(root, 0, bar.height).y;
            const footerTop = zone.footer.mapToItem(root, 0, 0).y;
            fuzzyCompare(barBottom, footerTop, 1);

            mouseMove(root, root.width / 2, 10);  // away
            tryCompare(zone.footer, "reveal", 0);
            verify(!bar.visible);
        }

        // e.g. while the pointer is on a menu of the video controls, which lies outside the zone
        function test_staysWhileHeld() {
            const zone = shownZone(controlsZoneComponent);
            zone.held = true;

            mouseMove(root, root.width / 2, 10);  // away
            wait(300);

            verify(zone.footer.shown);
            verify(zone.controlsBar.visible);
            zone.held = false;
            tryCompare(zone.footer, "reveal", 0);
        }

        function test_showsAndHidesTheTagPane() {
            const zone = shownZone(libraryZoneComponent);
            const toggle = findChild(zone, "tagPaneToggle");
            verify(toggle.visible && toggle.checked);

            mouseClick(toggle);

            verify(!TestServices.tagPaneLayout.open);
            verify(!toggle.checked);

            mouseClick(toggle);

            verify(TestServices.tagPaneLayout.open);
        }

        // While the tag pane is open, the details stay without the pointer near.
        function test_staysShownWhilePinned() {
            const zone = createTemporaryObject(libraryZoneComponent, root, {pinned: true});
            mouseMove(root, root.width / 2, 10);  // over the image

            tryCompare(zone.footer, "reveal", 1);
            wait(100);
            verify(zone.footer.shown);

            zone.pinned = false;

            tryCompare(zone.footer, "visible", false);
        }

        // The tags are edited in the pane, so it stays open meanwhile.
        function test_keepsThePaneOpenWhileEditing() {
            const zone = shownZone(libraryZoneComponent);
            TestServices.paneTagEditor.startEditing();

            verify(!findChild(zone, "tagPaneToggle").enabled);

            TestServices.paneTagEditor.cancel();

            verify(findChild(zone, "tagPaneToggle").enabled);
        }

        // A local file has no tags.
        function test_hasNoTagPaneButtonWithoutALibraryItem() {
            const zone = shownZone();

            verify(!findChild(zone, "tagPaneToggle").visible);
        }

        // No "0 × 0" before the player has opened it
        function test_showsTheSizeOfALocalVideoOnceKnown() {
            TestServices.viewer.openFile("/videos/waves.mp4");
            const zone = shownZone();
            verify(!zone.footer.summary.includes("×"), zone.footer.summary);

            TestServices.viewer.setVideoDisplaySize(Qt.size(360, 640));

            verify(zone.footer.summary.includes("360 × 640"), zone.footer.summary);
        }

        function test_namesTheCameraAndTheSoftwareTheFileNames() {
            TestServices.showLibraryPhoto("Canon EOS 6D", "<b>Sample</b> Editor");
            const zone = shownZone();
            zone.footer.expanded = true;
            const shownText = name => {
                const row = findChild(zone, name);
                return row.visible ? row.content[0].text : "(hidden)";
            };
            compare(shownText("cameraRow"), "Canon EOS 6D");
            compare(shownText("softwareRow"), "<b>Sample</b> Editor");
            compare(findChild(zone, "softwareRow").content[0].textFormat, Text.PlainText);

            TestServices.showLibraryPhoto("", "Sample Studio");
            compare(shownText("cameraRow"), "(hidden)");
            compare(shownText("softwareRow"), "Sample Studio");

            TestServices.showLibraryPhoto("Canon EOS 6D", "");
            compare(shownText("cameraRow"), "Canon EOS 6D");
            compare(shownText("softwareRow"), "(hidden)");
        }

        function test_hidesWhenThePointerLeaves() {
            const zone = shownZone();

            mouseMove(root, root.width / 2, 10);

            tryCompare(zone.footer, "visible", false);
        }
    }
}
