// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// With the tag pane's editor, on a photo of a server that applies the changes it is sent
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

        readonly property TagEditor editor: TestServices.paneTagEditor
        property int actionsRun: 0

        function initTestCase() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
        }

        function init() {
            actionsRun = 0;
            TestServices.showSamplePhoto();
            editor.startEditing();
            verify(editor.addTag("general", "dune"));
        }

        function cleanup() {
            dialog.close();
            editor.cancel();  // the unsaved changes go
        }

        function test_theActionFollowsTheSave() {
            dialog.settle(editor, () => ++actionsRun);
            tryCompare(dialog, "opened", true);

            dialog.accept();

            tryCompare(this, "actionsRun", 1);
        }

        // Refused again with the same message, so nothing changes that would say so: the action is forgotten anyway.
        function test_aRefusedSaveForgetsTheAction() {
            editor.setTypedName("general", "a,b");
            editor.save();
            verify(editor.errorMessage.length > 0);
            dialog.settle(editor, () => ++actionsRun);
            tryCompare(dialog, "opened", true);

            dialog.accept();

            editor.setTypedName("general", "");
            editor.save();
            tryCompare(editor, "editing", false);  // saved
            wait(50);
            compare(actionsRun, 0);
        }
    }
}
