// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// A sidebar's section with one choice of several, such as the sort order
ColumnLayout {
    id: section

    required property string title
    // {value, text, name}: name is the button's objectName. A choice may have an action (a Controls.Action), shown as
    // an icon beside it while it is the current one.
    required property var choices
    required property int current
    property list<int> hiddenValues  // choices not possible now; the others keep their buttons

    signal chosen(int value)

    spacing: Kirigami.Units.smallSpacing

    Controls.ButtonGroup {
        id: group
    }

    Kirigami.Heading {
        Layout.topMargin: Kirigami.Units.largeSpacing
        level: 4
        text: section.title
    }

    Repeater {
        model: section.choices

        RowLayout {
            id: row

            required property var modelData
            readonly property Controls.Action besideAction: modelData.action ?? null

            Layout.fillWidth: true
            visible: !section.hiddenValues.includes(modelData.value)
            spacing: Kirigami.Units.smallSpacing

            Controls.RadioButton {
                id: button

                objectName: row.modelData.name
                Layout.fillWidth: row.besideAction !== null
                text: row.modelData.text
                checked: section.current === row.modelData.value
                Controls.ButtonGroup.group: group
                onToggled: section.chosen(row.modelData.value)
            }

            // No taller than the radio button, so this row is spaced like the others
            IconButton {
                objectName: row.modelData.name + "Action"
                Layout.preferredHeight: button.implicitHeight
                Layout.preferredWidth: button.implicitHeight
                padding: 0
                icon.width: Kirigami.Units.iconSizes.small
                icon.height: Kirigami.Units.iconSizes.small
                visible: row.besideAction !== null && button.checked
                action: row.besideAction
            }
        }
    }
}
