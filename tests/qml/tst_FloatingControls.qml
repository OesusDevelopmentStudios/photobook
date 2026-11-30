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

        function openedOverlay(): FloatingControls {
            const overlay = createTemporaryObject(overlayComponent, root);
            mouseMove(root, root.width / 2, 10);  // over the media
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

        function test_hiddenOverlayShowsNothing() {
            const overlay = openedOverlay();

            overlay.visible = false;

            verify(!overlay.shown);
        }
    }
}
