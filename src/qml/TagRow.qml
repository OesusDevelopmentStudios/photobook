// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// One namespace while tags are edited, a row of TagRowsEditor.namespaceRows: its name, and its dropdown or its tags
// and the field to add one
GridLayout {
    id: row

    required property TagRowsEditor editor
    property bool nameBeside: false  // the name left of the rest, not above it
    property bool offersNewAlbum: false  // the album field has a button for a new album: newAlbumRequested()

    // The model's roles
    required property string namespaceName
    required property bool dropdown
    required property bool fixedValues
    required property bool mandatory
    required property bool keepable
    required property string noneText
    required property var options
    required property string value
    required property bool changed
    required property var tags

    signal newAlbumRequested(string typedName)

    columns: nameBeside ? 2 : 1
    columnSpacing: Kirigami.Units.largeSpacing
    rowSpacing: Kirigami.Units.smallSpacing

    Controls.Label {
        // Beside: in line with the first line of the rest
        readonly property real firstLineHeight: row.dropdown ? valueBox.implicitHeight
                                                             : chips.count > 0 ? chips.itemAt(0).implicitHeight
                                                                               : addField.implicitHeight

        Layout.preferredWidth: row.nameBeside ? Kirigami.Units.gridUnit * 7 : -1
        Layout.preferredHeight: row.nameBeside ? Math.max(implicitHeight, firstLineHeight) : -1
        Layout.alignment: Qt.AlignTop
        horizontalAlignment: row.nameBeside ? Text.AlignRight : Text.AlignLeft
        verticalAlignment: Text.AlignVCenter
        text: row.namespaceName + ":"
        color: Kirigami.Theme.disabledTextColor
        elide: Text.ElideRight
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        TagValueBox {
            id: valueBox

            objectName: "valueBox_" + row.namespaceName
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * 12
            visible: row.dropdown
            editor: row.editor
            namespaceName: row.namespaceName
            options: row.options
            value: row.value
            changed: row.changed
            fixedValues: row.fixedValues
            mandatory: row.mandatory
            keepable: row.keepable
            noneText: row.noneText
        }

        Flow {
            Layout.fillWidth: true
            visible: chips.count > 0
            spacing: Kirigami.Units.smallSpacing

            Repeater {
                id: chips

                model: row.dropdown ? [] : row.tags

                delegate: TagChip {
                    editor: row.editor
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: !row.dropdown
            spacing: Kirigami.Units.smallSpacing

            TagNameField {
                id: addField

                objectName: "tagField_" + row.namespaceName
                Layout.fillWidth: true
                editor: row.editor
                namespaceName: row.namespaceName
            }

            IconButton {
                objectName: "newAlbum_" + row.namespaceName
                visible: row.namespaceName === "album" && row.offersNewAlbum
                enabled: !row.editor.busy
                icon.name: "list-add"
                text: KI18n.i18nc("@action:button", "New Album…")
                onClicked: row.newAlbumRequested(addField.text)
            }
        }
    }
}
