// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 300
    height: 300

    Controls.Action {
        id: rollAgain

        icon.name: "media-playlist-shuffle"
        text: "Roll Again"
    }

    Component {
        id: listComponent

        ChoiceList {
            width: root.width
            title: "Order"
            choices: [
                {value: 0, name: "up", text: "Up"},
                {value: 1, name: "down", text: "Down"},
                {value: 2, name: "dice", text: "Dice", action: rollAgain},
            ]
            current: 0
        }
    }

    Component {
        id: spyComponent

        SignalSpy {}
    }

    TestCase {
        name: "ChoiceList"
        when: windowShown

        function shownList(properties = {}): ChoiceList {
            const list = createTemporaryObject(listComponent, root, properties);
            waitForRendering(list);
            return list;
        }

        function test_checksTheCurrentChoice() {
            const list = shownList({current: 1});
            verify(findChild(list, "down").checked && !findChild(list, "up").checked);

            list.current = 0;

            verify(findChild(list, "up").checked && !findChild(list, "down").checked);
        }

        function test_tellsWhatWasChosen() {
            const list = shownList();
            const chosen = createTemporaryObject(spyComponent, root, {target: list, signalName: "chosen"});

            mouseClick(findChild(list, "down"));

            compare(chosen.count, 1);
            compare(chosen.signalArguments[0][0], 1);
        }

        function test_hidesWhatIsNotPossible() {
            const list = shownList();
            const down = findChild(list, "down");
            verify(down.visible);

            list.hiddenValues = [1];

            verify(!down.visible);
            verify(findChild(list, "up").visible && findChild(list, "dice").visible);
        }

        function test_offersTheActionOfTheCurrentChoiceOnly() {
            const list = shownList();
            const triggered = createTemporaryObject(spyComponent, root, {target: rollAgain, signalName: "triggered"});
            const button = findChild(list, "diceAction");
            verify(!button.visible && !findChild(list, "upAction").visible);  // the current one has none

            list.current = 2;

            verify(button.visible);
            compare(button.text, "Roll Again");
            waitForRendering(list);
            mouseClick(button);
            compare(triggered.count, 1);
        }
    }
}
