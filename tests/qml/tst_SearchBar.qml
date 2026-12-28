// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 400
    height: 300

    TestCase {
        name: "SearchBar"
        when: windowShown

        Component {
            id: barComponent

            SearchBar {
                width: 300
                placeholderText: "Filter albums…"
            }
        }

        Component {
            id: spyComponent

            SignalSpy {}
        }

        TextMetrics {
            id: placeholderMetrics

            text: "Filter albums…"
        }

        function focusedBar(): SearchBar {
            const bar = createTemporaryObject(barComponent, root);
            bar.forceActiveFocus();
            return bar;
        }

        function spyOn(bar: SearchBar, signalName: string): SignalSpy {
            return createTemporaryObject(spyComponent, root, {target: bar, signalName: signalName});
        }

        function test_enterIsAcceptedNotALineBreak() {
            const bar = focusedBar();
            const accepted = spyOn(bar, "accepted");
            keyClick("g");

            keyClick(Qt.Key_Return);
            keyClick(Qt.Key_Return, Qt.ShiftModifier);

            compare(accepted.count, 1);  // not with Shift
            compare(bar.text, "g");
        }

        function test_tabAddsNoTab() {
            const bar = focusedBar();
            keyClick("g");

            keyClick(Qt.Key_Tab);

            compare(bar.text, "g");
        }

        function test_typingIsAnEditSettingIsNot() {
            const bar = focusedBar();
            const edits = spyOn(bar, "textEdited");

            bar.setText("garden", 6);
            keyClick("s");

            compare(edits.count, 1);
            compare(bar.text, "gardens");
        }

        function test_pastedLineBreaksBecomeSpaces() {
            const bar = focusedBar();

            bar.text = "beach\nkid\tsummer";

            compare(bar.text, "beach kid summer");
        }

        // Room for the search icon and the placeholder, none for the clear button, which an empty field does not show
        function test_thePlaceholderFitsANarrowField() {
            const wide = createTemporaryObject(barComponent, root);
            const narrow = createTemporaryObject(barComponent, root, {
                width: Math.ceil(placeholderMetrics.advanceWidth) + Kirigami.Units.iconSizes.sizeForLabels
                       + Kirigami.Units.smallSpacing * 5});
            waitForRendering(narrow);

            compare(narrow.implicitHeight, wide.implicitHeight);  // one line
        }

        function test_theClearButtonEmptiesIt() {
            const bar = focusedBar();
            const edits = spyOn(bar, "textEdited");
            const clear = findChild(bar, "clearSearchButton");
            verify(!clear.visible);
            bar.setText("garden", 6);
            verify(clear.visible);

            mouseClick(clear);

            compare(bar.text, "");
            compare(edits.count, 1);
            verify(bar.activeFocus);
        }

        // A field built on it, e.g. the library's with its suggestions, takes keys first.
        function test_aKeyTakenFirstIsNotHandledAgain() {
            const bar = focusedBar();
            const accepted = spyOn(bar, "accepted");
            bar.keyPressed.connect(event => {
                if (event.key === Qt.Key_Return) {
                    event.accepted = true;
                }
            });

            keyClick(Qt.Key_Return);

            compare(accepted.count, 0);
        }
    }
}
