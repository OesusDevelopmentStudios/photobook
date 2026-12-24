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

        function test_asksAboutAnAlbum() {
            dialog.settle(editor, () => ++actionsRun);
            compare(dialog.subtitle, "Save the changes to this item's tags?");
            dialog.reject();
            const album = TestServices.albumEditor;
            tryVerify(() => TestServices.deleterConnection.mayDeleteMedia);
            TestServices.openSampleAlbum();
            tryVerify(() => album.canEdit);
            album.startEditing();
            album.newName = "Another";

            dialog.settle(album, () => ++actionsRun);

            compare(dialog.subtitle, "Save the changes to this album?");
            tryCompare(dialog, "opened", true);
            dialog.discarded();
            compare(actionsRun, 1);
            verify(!album.hasChanges);
        }

        function test_asksAboutManyAlbums() {
            const albums = TestServices.albums;
            const bulk = TestServices.bulkAlbumEditor;
            tryCompare(albums, "count", 2);
            albums.toggleSelected(0);
            albums.toggleSelected(1);
            tryVerify(() => bulk.setSingleValue("rating", "private"));

            dialog.settle(bulk, () => ++actionsRun);
            tryCompare(dialog, "opened", true);
            compare(dialog.title, "Changes Not Applied");
            compare(dialog.subtitle, "Apply the changes to the 2 selected albums?");
            dialog.applied();
            tryCompare(this, "actionsRun", 1);  // once applied
            verify(!bulk.hasChanges);

            verify(bulk.setSingleValue("rating", "public"));
            albums.clearSelection();
            tryCompare(dialog, "visible", false);
            dialog.settle(bulk, () => ++actionsRun);
            tryCompare(dialog, "opened", true);
            compare(dialog.subtitle, "No album is selected to apply the changes to.");
            dialog.discarded();
            compare(actionsRun, 2);
            verify(!bulk.hasChanges);
            albums.stopSelecting();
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
