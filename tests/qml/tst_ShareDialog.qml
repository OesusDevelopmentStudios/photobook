// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook

// With targets that send nothing: the clipboard, which on the offscreen platform stays in the process, and Bluetooth,
// which first asks for the device.
Item {
    id: root

    width: 800
    height: 600

    TestCase {
        id: testCase

        name: "ShareDialog"
        when: windowShown

        property list<string> events

        Component {
            id: dialogComponent

            ShareDialog {
                file: "file:///photos/beach.jpg"
                mimeType: "image/jpeg"
                onAboutToShow: testCase.events.push("opened")
                onFailed: message => testCase.events.push(message)
                Component.onDestruction: testCase.events.push("gone")
            }
        }

        function init() {
            events = [];
        }

        // Nothing to ask: no dialog flashes up.
        function test_sendsWithoutADialogWhereNothingIsAsked() {
            dialogComponent.createObject(root, {target: "clipboardplugin"});

            tryCompare(testCase, "events", ["gone"]);
        }

        function test_opensForATargetsQuestions() {
            const dialog = dialogComponent.createObject(root, {target: "bluetoothplugin"});
            tryCompare(testCase, "events", ["opened"]);
            verify(findChild(dialog.contentItem, "jobView").height >= Kirigami.Units.gridUnit * 14);

            dialog.close();

            tryCompare(testCase, "events", ["opened", "gone"]);
        }

        function test_saysThatATargetIsGone() {
            dialogComponent.createObject(root, {target: "noplugin"});

            tryCompare(testCase, "events", ["It is no longer available.", "gone"]);
        }
    }
}
