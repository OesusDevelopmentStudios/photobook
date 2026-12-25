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
                sourceRow: 4
                thumbnailUrl: ""
                largeThumbnailUrl: ""
                fileName: "beach.jpg"
                takenAt: new Date(2025, 6, 14)
                mediaWidth: 400
                mediaHeight: 300
                selected: false
                isVideo: false
                durationText: ""
                variantCount: 0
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
            const corner = badge.mapToItem(tile, badge.width, 0);
            verify(corner.x > tile.width / 2 && corner.y < tile.height / 2, "in the top-right corner");
        }

        function test_showsHowManyVariantsThereAre() {
            const tile = createTemporaryObject(tileComponent, root, {isVideo: true, durationText: "3:42",
                                                                     variantCount: 3});

            const badge = findChild(tile, "variantsBadge");
            verify(badge.visible);
            compare(badge.text, "3");
            compare(badge.Accessible.name, "3 variants");
            tryVerify(() => badge.mapToItem(tile, 0, 0).x
                            >= videoBadge(tile).mapToItem(tile, videoBadge(tile).width, 0).x);
        }

        function test_aPhotoHasNoBadge() {
            const tile = createTemporaryObject(tileComponent, root);

            verify(!videoBadge(tile).visible);
            verify(!findChild(tile, "variantsBadge").visible);
        }

        // An empty circle while selecting, filled with a check once selected
        function test_marksWhatCanBeSelectedAndWhatIs() {
            const tile = createTemporaryObject(tileComponent, root);
            const mark = findChild(tile, "selectionMark");
            const check = findChild(tile, "selectionCheck");
            verify(!mark.visible);

            tile.selecting = true;

            verify(mark.visible && !check.visible);
            compare(mark.border.width, 2);

            tile.selected = true;

            verify(mark.visible && check.visible);
            compare(mark.border.width, 0);
        }

        function test_anInsetMakesItSmallerOnEverySide() {
            const tile = createTemporaryObject(tileComponent, root);
            const thumbnail = findChild(tile, "thumbnailFrame");
            const full = thumbnail.width;

            tile.inset = 10;

            tryCompare(thumbnail, "width", full - 20);
            compare(thumbnail.x, tile.padding + 10);
            compare(thumbnail.height, full - 20);
            compare(findChild(tile, "tileFrame").width, tile.width - 20);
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
