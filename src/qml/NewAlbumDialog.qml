// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// A new album's name, tag and category. Add puts its tag among the editor's changes; the album is made when they are
// sent.
Kirigami.Dialog {
    id: dialog

    required property NewAlbumForm form
    property TagRowsEditor editor: null

    function openFor(targetEditor: TagRowsEditor, typedName: string) {
        editor = targetEditor;
        form.start(typedName);
        categoryBox.showCategory();
        open();
        nameField.forceActiveFocus();
    }

    title: KI18n.i18nc("@title:window", "New Album")
    padding: Kirigami.Units.largeSpacing
    preferredWidth: Kirigami.Units.gridUnit * 20
    standardButtons: Kirigami.Dialog.Cancel
    customFooterActions: [
        Kirigami.Action {
            objectName: "addNewAlbum"
            icon.name: "list-add"
            text: KI18n.i18nc("@action:button", "Add")
            enabled: dialog.form.tag.trim().length > 0 && !dialog.form.busy
            onTriggered: dialog.form.confirm()
        }
    ]

    // The form is shared by every editor's window: only the open one takes its answer.
    Connections {
        target: dialog.form
        enabled: dialog.visible

        function onConfirmed(tag: string, name: string, category: string) {
            dialog.editor?.addNewAlbum(tag, name, category);
            dialog.close();
        }
    }

    ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        Controls.Label {
            text: KI18n.i18nc("@label:textbox an album's name", "Name")
        }

        Controls.TextField {
            id: nameField

            objectName: "newAlbumName"
            Layout.fillWidth: true
            text: dialog.form.name
            enabled: !dialog.form.busy
            onTextEdited: dialog.form.name = text
            onAccepted: dialog.form.confirm()
        }

        Controls.Label {
            Layout.topMargin: Kirigami.Units.smallSpacing
            text: KI18n.i18nc("@label:textbox the tag that puts photos in an album", "Tag")
        }

        Controls.TextField {
            objectName: "newAlbumTag"
            Layout.fillWidth: true
            text: dialog.form.tag
            enabled: !dialog.form.busy
            onTextEdited: dialog.form.tag = text
            onAccepted: dialog.form.confirm()
        }

        Controls.Label {
            Layout.topMargin: Kirigami.Units.smallSpacing
            text: KI18n.i18nc("@label:listbox an album's category", "Category")
        }

        // Set, not bound: choosing an entry would end a binding.
        Controls.ComboBox {
            id: categoryBox

            readonly property string noValue: "–"

            function showCategory() {
                currentIndex = Math.max(0, model.indexOf(dialog.form.category));
            }

            objectName: "newAlbumCategory"
            Layout.fillWidth: true
            model: [noValue].concat(dialog.form.categories)
            enabled: !dialog.form.busy
            onModelChanged: showCategory()
            onActivated: index => dialog.form.category = index === 0 ? "" : model[index]
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            visible: text.length > 0
            type: Kirigami.MessageType.Error
            text: PlainText.shown(dialog.form.errorMessage)
        }
    }
}
