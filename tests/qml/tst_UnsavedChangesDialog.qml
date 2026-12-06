// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// With the hidden filter editor, logged in to a server that keeps the filters
Item {
    id: root

    width: 600
    height: 400

    UnsavedChangesDialog {
        id: dialog
    }

    TestCase {
        name: "UnsavedChangesDialog"
        when: windowShown

        readonly property HiddenFilterEditor editor: TestServices.hiddenFilterEditor
        property int actionsRun: 0

        function initTestCase() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
        }

        function init() {
            actionsRun = 0;
            editor.load();
            tryCompare(editor, "loading", false);
            verify(editor.addTag("", "character:*"));
        }

        function cleanup() {
            dialog.close();
            editor.load();  // the unsaved changes go
            tryCompare(editor, "loading", false);
        }

        function test_theActionFollowsTheSave() {
            dialog.settle(editor, () => ++actionsRun);
            tryCompare(dialog, "opened", true);

            dialog.accept();

            tryCompare(this, "actionsRun", 1);
        }

        // Refused again with the same message, so nothing changes that would say so: the action is forgotten anyway.
        function test_aRefusedSaveForgetsTheAction() {
            editor.setTypedName("", "-rating:public");
            editor.save();
            verify(editor.errorMessage.length > 0);
            dialog.settle(editor, () => ++actionsRun);
            tryCompare(dialog, "opened", true);

            dialog.accept();

            editor.setTypedName("", "");
            editor.save();
            tryCompare(editor, "saving", false);
            verify(!editor.hasChanges);
            wait(50);
            compare(actionsRun, 0);
        }
    }
}
