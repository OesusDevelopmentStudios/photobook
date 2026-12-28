// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The account server has the album garden, and the album categories comic and portfolio.
Item {
    id: root

    width: 800
    height: 600

    TestCase {
        name: "NewAlbumDialog"
        when: windowShown

        Component {
            id: dialogComponent

            NewAlbumDialog {
                form: TestServices.newAlbumForm
            }
        }

        Component {
            id: editorComponent

            FakeTagRowsEditor {}
        }

        function initTestCase() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
        }

        function openedFor(editor: FakeTagRowsEditor, typedName: string): NewAlbumDialog {
            const dialog = createTemporaryObject(dialogComponent, root);
            dialog.openFor(editor, typedName);
            tryCompare(dialog, "opened", true);
            return dialog;
        }

        function test_startsWithWhatWasTyped() {
            const dialog = openedFor(createTemporaryObject(editorComponent, root), " Garden Party ");

            compare(findChild(dialog, "newAlbumName").text, "Garden Party");
            compare(findChild(dialog, "newAlbumTag").text, "garden_party");
            verify(findChild(dialog, "newAlbumName").activeFocus);
            compare(findChild(dialog, "newAlbumCategory").currentText, "–");
            tryCompare(findChild(dialog, "newAlbumCategory"), "count", 3);  // none, comic, portfolio
        }

        // Until the tag is typed in itself
        function test_theTagFollowsTheName() {
            const dialog = openedFor(createTemporaryObject(editorComponent, root), "");
            const tag = findChild(dialog, "newAlbumTag");

            keyClick("A");
            keyClick(Qt.Key_Space);
            keyClick("B");
            compare(tag.text, "a_b");
            mouseClick(tag);
            keyClick("c");
            mouseClick(findChild(dialog, "newAlbumName"));
            keyClick("d");

            compare(tag.text, "a_bc");
        }

        function test_addHandsTheAlbumToTheEditor() {
            const editor = createTemporaryObject(editorComponent, root);
            const dialog = openedFor(editor, "Garden Party");

            dialog.customFooterActions[0].trigger();

            tryCompare(editor, "calls", ["addTag album garden_party"]);
            tryCompare(dialog, "opened", false);
        }

        function test_staysOpenForATagAnAlbumHas() {
            const editor = createTemporaryObject(editorComponent, root);
            const dialog = openedFor(editor, "Garden");

            dialog.customFooterActions[0].trigger();

            tryCompare(TestServices.newAlbumForm, "errorMessage", "An album has this tag already.");
            verify(dialog.opened);
            compare(editor.calls, []);
        }

        function test_addNeedsATag() {
            const dialog = openedFor(createTemporaryObject(editorComponent, root), "");

            verify(!dialog.customFooterActions[0].enabled);
        }
    }
}
