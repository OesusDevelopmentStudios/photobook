// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 800
    height: 400

    TestCase {
        name: "FloatingControls"
        when: windowShown

        Component {
            id: overlayComponent

            FloatingControls {
                anchors.fill: parent
                visible: false
                hideDelay: 200
                controls: Rectangle {
                    implicitHeight: 40
                }
            }
        }

        // e.g. a slideshow's bar at the top and a video's controls at the bottom
        Component {
            id: twoBarsComponent

            FloatingControls {
                anchors.fill: parent
                visible: false
                hideDelay: 200
                controls: Rectangle {
                    implicitHeight: 40
                }
                topControls: Rectangle {
                    implicitWidth: 300
                    implicitHeight: 40
                }
            }
        }

        function openedOverlay(component = overlayComponent): FloatingControls {
            const overlay = createTemporaryObject(component, root);
            mouseMove(root, root.width / 2, root.height / 2);  // over the media
            overlay.visible = true;
            return overlay;
        }

        function test_showsAtFirstThenHides() {
            const overlay = openedOverlay();

            verify(overlay.shown);
            tryCompare(overlay, "shown", false);
            tryCompare(overlay.controlsItem.parent, "visible", false);  // faded out
        }

        function test_aMovingPointerShowsThemAgain() {
            const overlay = openedOverlay();
            tryCompare(overlay, "shown", false);

            mouseMove(root, root.width / 2, 30);

            verify(overlay.shown);
        }

        function test_stayWhileHeld() {
            const overlay = openedOverlay();

            overlay.held = true;
            wait(400);

            verify(overlay.shown);
            overlay.held = false;
            verify(!overlay.shown);
        }

        function test_stayWhileThePointerIsOnThem() {
            const overlay = openedOverlay();
            const controls = overlay.controlsItem;

            mouseMove(controls, controls.width / 2, controls.height / 2);
            wait(400);

            verify(overlay.shown);
        }

        function test_bothBarsComeAndGoTogether() {
            const overlay = openedOverlay(twoBarsComponent);
            const top = overlay.topControlsItem;
            const bottom = overlay.controlsItem;
            verify(top.mapToItem(root, 0, 0).y < bottom.mapToItem(root, 0, 0).y, "the top bar is above");
            compare(top.width, 300);

            tryCompare(top.parent, "visible", false);
            verify(!bottom.parent.visible);
            mouseMove(root, root.width / 2, root.height / 2 + 10);
            tryCompare(top.parent, "visible", true);
            verify(bottom.parent.visible);
        }

        function test_stayWhileThePointerIsOnTheTopBar() {
            const overlay = openedOverlay(twoBarsComponent);
            const top = overlay.topControlsItem;

            mouseMove(top, top.width / 2, top.height / 2);
            wait(400);

            verify(overlay.shown);
        }

        function test_hiddenOverlayShowsNothing() {
            const overlay = openedOverlay();

            overlay.visible = false;

            verify(!overlay.shown);
        }
    }
}
