// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The server renames vacation_2015 to any name but garden's, which another album has.
Item {
    id: root

    width: 800
    height: 600

    TestCase {
        name: "RenameAlbumDialog"
        when: windowShown

        Component {
            id: dialogComponent

            RenameAlbumDialog {
                albums: TestServices.albums
            }
        }

        SignalSpy {
            id: renames

            target: TestServices.albums
            signalName: "albumRenamed"
        }

        function initTestCase() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
            tryCompare(TestServices.albums, "count", 2);
        }

        function init() {
            renames.clear();
        }

        function openedDialog(): RenameAlbumDialog {
            const dialog = createTemporaryObject(dialogComponent, root);
            dialog.openFor("vacation_2015");
            tryCompare(dialog, "opened", true);
            return dialog;
        }

        function renameButton(dialog: RenameAlbumDialog): Kirigami.Action {
            return dialog.customFooterActions[0];
        }

        function typeName(dialog: RenameAlbumDialog, name: string) {
            const field = findChild(dialog, "albumNameField");
            field.selectAll();
            keyClick(Qt.Key_Delete);
            for (const key of name) {
                keyClick(key);
            }
        }

        // As shown, all of it selected, so typing replaces it
        function test_startsWithTheShownName() {
            const dialog = openedDialog();
            const field = findChild(dialog, "albumNameField");

            compare(field.text, "vacation 2015");
            compare(field.selectedText, "vacation 2015");
            tryCompare(field, "activeFocus", true);
        }

        // The server would write these as the name the album has.
        function test_offersRenameOnlyForAnotherName() {
            const dialog = openedDialog();
            verify(!renameButton(dialog).enabled);

            for (const same of ["Vacation 2015", "vacation_2015 ", "   "]) {
                findChild(dialog, "albumNameField").text = same;
                verify(!renameButton(dialog).enabled, same);
            }

            findChild(dialog, "albumNameField").text = "summer";
            verify(renameButton(dialog).enabled);
        }

        function test_renamesAndCloses() {
            const dialog = openedDialog();
            typeName(dialog, "summer trip");

            keyClick(Qt.Key_Return);

            tryCompare(renames, "count", 1);
            compare(renames.signalArguments[0][0], "vacation_2015");
            compare(renames.signalArguments[0][1], "summer_trip");
            tryCompare(dialog, "opened", false);
        }

        function test_saysWhenTheNameIsTaken() {
            const dialog = openedDialog();
            findChild(dialog, "albumNameField").text = "garden";

            renameButton(dialog).trigger();

            tryCompare(findChild(dialog, "renameError"), "visible", true);
            compare(findChild(dialog, "renameError").text, "There is an album called “garden” already.");
            verify(dialog.opened);
            compare(renames.count, 0);

            findChild(dialog, "albumNameField").text = "garden party";
            renameButton(dialog).trigger();

            tryCompare(dialog, "opened", false);
            compare(renames.count, 1);
        }
    }
}
