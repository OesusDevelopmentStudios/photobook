// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 800
    height: 600

    TestCase {
        name: "DeleteDialog"
        when: windowShown

        Component {
            id: dialogComponent

            DeleteDialog {}
        }

        SignalSpy {
            id: confirmations

            signalName: "deleteConfirmed"
        }

        function openedDialog(count: int): DeleteDialog {
            const dialog = createTemporaryObject(dialogComponent, root, {count: count});
            confirmations.target = dialog;
            confirmations.clear();
            dialog.open();
            tryCompare(dialog, "opened", true);
            return dialog;
        }

        function test_namesOneItem() {
            const dialog = openedDialog(1);

            compare(dialog.title, "Delete This Photo or Video?");
            compare(dialog.subtitle, "Nobody sees it any more. An admin can bring it back within 7 days.");
        }

        function test_namesHowMany() {
            const dialog = openedDialog(3);

            compare(dialog.title, "Delete 3 Photos and Videos?");
            compare(dialog.subtitle, "Nobody sees them any more. An admin can bring them back within 7 days.");
        }

        function test_deleteConfirmsAndCloses() {
            const dialog = openedDialog(1);

            dialog.customFooterActions[0].trigger();

            compare(confirmations.count, 1);
            tryCompare(dialog, "opened", false);
        }

        function test_cancelConfirmsNothing() {
            const dialog = openedDialog(1);

            dialog.reject();

            tryCompare(dialog, "opened", false);
            compare(confirmations.count, 0);
        }
    }
}
