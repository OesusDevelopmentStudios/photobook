// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// One setting of a SettingsSection: its label above it.
ColumnLayout {
    id: field

    required property string label
    default property alias control: body.data

    Layout.fillWidth: true
    spacing: Kirigami.Units.smallSpacing

    Controls.Label {
        Layout.fillWidth: true
        text: field.label
        wrapMode: Text.Wrap
    }

    ColumnLayout {
        id: body

        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing
    }
}
