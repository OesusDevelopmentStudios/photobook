// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// Renames an album for everyone. It stays open until the server has renamed it, and shows why the server refused,
// e.g. a name another album has.
Kirigami.Dialog {
    id: dialog

    required property Albums albums

    property string albumName  // as stored or as shown
    property string errorMessage

    readonly property string newName: nameField.text.trim()
    // Another name: the server writes " " as "_" and in lower case.
    readonly property bool canRename: newName.length > 0 && !albums.renaming
                                      && shown(newName).toLowerCase() !== shown(albumName).toLowerCase()

    function openFor(name: string) {
        albumName = name;
        errorMessage = "";
        nameField.text = shown(name);
        open();
        nameField.selectAll();
        nameField.forceActiveFocus();
    }

    function shown(name: string): string {
        return name.replace(/_/g, " ");
    }

    function rename() {
        if (canRename) {
            errorMessage = "";
            albums.renameAlbum(albumName, newName);
        }
    }

    title: KI18n.i18nc("@title:window", "Rename Album")
    preferredWidth: Kirigami.Units.gridUnit * 20
    padding: Kirigami.Units.largeSpacing
    standardButtons: Kirigami.Dialog.Cancel
    customFooterActions: [
        Kirigami.Action {
            icon.name: "edit-rename"
            text: KI18n.i18nc("@action:button", "Rename")
            enabled: dialog.canRename
            onTriggered: dialog.rename()
        }
    ]

    Connections {
        target: dialog.albums

        function onAlbumRenamed() {
            dialog.close();
        }

        function onRenameFailed(message: string) {
            dialog.errorMessage = message;
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Kirigami.InlineMessage {
            objectName: "renameError"
            Layout.fillWidth: true
            type: Kirigami.MessageType.Error
            visible: dialog.errorMessage.length > 0
            text: dialog.errorMessage
        }

        Controls.TextField {
            id: nameField

            objectName: "albumNameField"
            Layout.fillWidth: true
            enabled: !dialog.albums.renaming
            onAccepted: dialog.rename()
        }
    }
}
