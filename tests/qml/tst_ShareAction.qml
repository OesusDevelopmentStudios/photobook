// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook

// With the targets KDE has here; which ones depends on the computer, but not these.
Item {
    TestCase {
        name: "ShareAction"

        Component {
            id: actionComponent

            ShareAction {}
        }

        SignalSpy {
            id: choices

            signalName: "targetChosen"
        }

        function names(action: ShareAction): list<string> {
            return action.children.map(target => target.text);
        }

        function test_listsTheTargetsOfAPhoto() {
            const action = createTemporaryObject(actionComponent, this, {mimeType: "image/jpeg"});
            tryVerify(() => action.hasTargets);

            const names = this.names(action);
            verify(names.includes("Send via Email"));
            verify(!names.includes("Upload to YouTube"));
            compare(names, [...names].sort((first, second) => first.localeCompare(second)));
        }

        // Copy is there already, and Imgur would publish a private photo with one click.
        function test_leavesOutCopyAndImgur() {
            const action = createTemporaryObject(actionComponent, this, {mimeType: "image/jpeg"});
            tryVerify(() => action.hasTargets);

            const plugins = action.children.map(target => target.pluginId);
            verify(!plugins.includes("clipboardplugin"));
            verify(!plugins.includes("imgurplugin"));
            // Known to KDE by these names, or leaving them out would do nothing
            const all = [];
            for (let index = 0; index < action.targets.count; ++index) {
                all.push(action.targets.objectAt(index).pluginId);
            }
            verify(all.includes("clipboardplugin"));
            verify(all.includes("imgurplugin"));
        }

        function test_followsTheType() {
            const action = createTemporaryObject(actionComponent, this, {mimeType: "image/jpeg"});
            tryVerify(() => action.hasTargets);

            action.mimeType = "video/mp4";

            tryVerify(() => names(action).includes("Upload to YouTube"));
            compare(names(action).filter(name => name === "Send via Email").length, 1);
        }

        function test_namesTheChosenTarget() {
            const action = createTemporaryObject(actionComponent, this, {mimeType: "image/jpeg"});
            tryVerify(() => action.hasTargets);
            choices.target = action;

            action.children.find(target => target.text === "Send via Email").trigger();

            compare(choices.count, 1);
            compare(choices.signalArguments[0][0], "emailplugin");
        }
    }
}
