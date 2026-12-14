// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 800
    height: 500

    // Stands in for files dragged from a file manager
    Rectangle {
        id: dragged

        width: 10
        height: 10
        Drag.keys: ["text/uri-list"]
        Drag.hotSpot: Qt.point(5, 5)
    }

    TestCase {
        name: "DropOverlay"
        when: windowShown

        Component {
            id: overlayComponent

            DropOverlay {
                anchors.fill: parent
            }
        }

        Component {
            id: spyComponent

            SignalSpy {}
        }

        function shownOverlay(zones: int): DropOverlay {
            return createTemporaryObject(overlayComponent, root, {zones: zones});
        }

        function cleanup() {
            dragged.Drag.active = false;
        }

        function dragTo(x: real, y: real) {
            dragged.x = x - 5;
            dragged.y = y - 5;
            dragged.Drag.active = true;  // once active, moving it moves the drag
        }

        function test_zonesFollowThePageAndTheConnection_data() {
            return [
                {tag: "library", page: "library", loggedIn: true, immersive: false, zones: DropOverlay.Zones.UploadAndOpen},
                {tag: "album overview", page: "albumOverview", loggedIn: true, immersive: false,
                 zones: DropOverlay.Zones.UploadAndOpen},
                {tag: "viewer", page: "viewer", loggedIn: true, immersive: false, zones: DropOverlay.Zones.UploadAndOpen},
                {tag: "slideshow", page: "viewer", loggedIn: true, immersive: true, zones: DropOverlay.Zones.None},
                {tag: "viewer, not connected", page: "viewer", loggedIn: false, immersive: false,
                 zones: DropOverlay.Zones.OpenOnly},
                {tag: "full screen, not connected", page: "viewer", loggedIn: false, immersive: true,
                 zones: DropOverlay.Zones.None},
                {tag: "welcome", page: "welcome", loggedIn: false, immersive: false, zones: DropOverlay.Zones.OpenOnly},
                {tag: "library, not connected", page: "library", loggedIn: false, immersive: false,
                 zones: DropOverlay.Zones.None},
                {tag: "other pages", page: "", loggedIn: true, immersive: false, zones: DropOverlay.Zones.None},
            ];
        }

        function test_zonesFollowThePageAndTheConnection(data) {
            const overlay = shownOverlay(DropOverlay.Zones.None);

            compare(overlay.zonesFor(data.page, data.loggedIn, data.immersive), data.zones);
        }

        function test_aDropUploadsOrOpensByWhereItFalls_data() {
            return [
                {tag: "left half: upload", zones: DropOverlay.Zones.UploadAndOpen, x: 100, signal: "uploadDropped"},
                {tag: "right half: open", zones: DropOverlay.Zones.UploadAndOpen, x: 700, signal: "openDropped"},
                {tag: "open alone: the whole window", zones: DropOverlay.Zones.OpenOnly, x: 100, signal: "openDropped"},
            ];
        }

        function test_aDropUploadsOrOpensByWhereItFalls(data) {
            const overlay = shownOverlay(data.zones);
            const uploads = createTemporaryObject(spyComponent, root, {target: overlay, signalName: "uploadDropped"});
            const opens = createTemporaryObject(spyComponent, root, {target: overlay, signalName: "openDropped"});

            overlay.takeDrop(["file:///photos/beach.jpg"], data.x);

            const [taken, other] = data.signal === "uploadDropped" ? [uploads, opens] : [opens, uploads];
            compare(taken.count, 1);
            compare(taken.signalArguments[0][0][0], "file:///photos/beach.jpg");
            compare(other.count, 0);
        }

        function test_showsTheZonesWhileDragging() {
            const overlay = shownOverlay(DropOverlay.Zones.UploadAndOpen);
            verify(!findChild(overlay, "dropZones").visible);

            dragTo(100, 250);

            tryVerify(() => findChild(overlay, "dropZones").visible);
            verify(findChild(overlay, "uploadZone").visible);
            verify(findChild(overlay, "uploadZone").lit);
            verify(!findChild(overlay, "openZone").lit);
            dragTo(700, 250);
            tryVerify(() => findChild(overlay, "openZone").lit);
            verify(!findChild(overlay, "uploadZone").lit);
        }

        function test_showsOpenAloneWhenNotConnected() {
            const overlay = shownOverlay(DropOverlay.Zones.OpenOnly);

            dragTo(100, 250);

            tryVerify(() => findChild(overlay, "dropZones").visible);
            verify(!findChild(overlay, "uploadZone").visible);
            verify(findChild(overlay, "openZone").lit);
        }

        // E.g. the Upload page, which takes drops itself
        function test_takesNoDropWithoutZones() {
            const overlay = shownOverlay(DropOverlay.Zones.None);

            dragTo(100, 250);
            wait(50);

            verify(!findChild(overlay, "dropZones").visible);
            verify(!findChild(overlay, "windowDrop").containsDrag);
        }
    }
}
