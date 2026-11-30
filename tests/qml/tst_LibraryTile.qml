// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 300
    height: 300

    TestCase {
        id: testCase

        name: "LibraryTile"
        when: windowShown

        Component {
            id: tileComponent

            LibraryTile {
                width: 200
                height: 200
                index: 4
                thumbnailUrl: ""
                largeThumbnailUrl: ""
                fileName: "beach.jpg"
                takenAt: new Date(2025, 6, 14)
                mediaWidth: 400
                mediaHeight: 300
                selected: false
                isVideo: false
                durationText: ""
            }
        }

        SignalSpy {
            id: opened

            signalName: "openRequested"
        }

        SignalSpy {
            id: toggled

            signalName: "selectionToggled"
        }

        SignalSpy {
            id: ranged

            signalName: "rangeSelected"
        }

        SignalSpy {
            id: menuAsked

            signalName: "menuRequested"
        }

        function clickedTile(modifiers: int, button = Qt.LeftButton, selecting = false): LibraryTile {
            const tile = createTemporaryObject(tileComponent, root, {selecting: selecting});
            for (const spy of [opened, toggled, ranged, menuAsked]) {
                spy.clear();
                spy.target = tile;
            }
            mouseClick(tile, tile.width / 2, tile.height / 2, button, modifiers);
            return tile;
        }

        function videoBadge(tile: LibraryTile): Item {
            return findChild(tile, "videoBadge");
        }

        function test_aVideoShowsItsLength() {
            const tile = createTemporaryObject(tileComponent, root, {isVideo: true, durationText: "3:42"});

            const badge = videoBadge(tile);
            verify(badge.visible);
            compare(badge.Accessible.name, "Video, 3:42");
            verify(badge.x + badge.width > tile.width / 2 && badge.y < tile.height / 2, "in the top-right corner");
        }

        function test_aPhotoHasNoBadge() {
            const tile = createTemporaryObject(tileComponent, root);

            verify(!videoBadge(tile).visible);
        }

        function test_click_data() {
            return [
                {tag: "opensOnAClick", modifiers: Qt.NoModifier, button: Qt.LeftButton, selecting: false, spy: opened,
                    args: [4]},
                {tag: "togglesOnAClickWhileSelecting", modifiers: Qt.NoModifier, button: Qt.LeftButton, selecting: true,
                    spy: toggled, args: [4]},
                {tag: "togglesWithCtrl", modifiers: Qt.ControlModifier, button: Qt.LeftButton, selecting: false,
                    spy: toggled, args: [4]},
                {tag: "selectsARangeWithShift", modifiers: Qt.ShiftModifier, button: Qt.LeftButton, selecting: false,
                    spy: ranged, args: [4, false]},
                {tag: "addsARangeWithCtrlShift", modifiers: Qt.ControlModifier | Qt.ShiftModifier,
                    button: Qt.LeftButton, selecting: false, spy: ranged, args: [4, true]},
                {tag: "asksForItsMenuOnARightClick", modifiers: Qt.NoModifier, button: Qt.RightButton,
                    selecting: false, spy: menuAsked, args: [4]},
            ];
        }

        function test_click(data) {
            clickedTile(data.modifiers, data.button, data.selecting);

            compare(data.spy.count, 1);
            for (let i = 0; i < data.args.length; ++i) {
                compare(data.spy.signalArguments[0][i], data.args[i]);
            }
            for (const other of [opened, toggled, ranged, menuAsked]) {
                if (other !== data.spy) {
                    compare(other.count, 0, other.signalName);
                }
            }
        }
    }
}
