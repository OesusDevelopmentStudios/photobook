// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// While an album is edited: its name and tag, above its rating and tags
ColumnLayout {
    id: details

    required property AlbumEditor editor

    component Heading: Controls.Label {
        font.bold: true
    }

    component DetailField: Controls.TextField {
        signal typed(string text)

        Layout.fillWidth: true
        Layout.bottomMargin: Kirigami.Units.smallSpacing
        enabled: !details.editor.busy
        onTextEdited: typed(text)
        onAccepted: details.editor.save()
    }

    spacing: Kirigami.Units.smallSpacing

    Heading {
        text: KI18n.i18nc("@label:textbox of an album", "Name")
    }

    DetailField {
        objectName: "albumNameField"
        text: details.editor.newName
        onTyped: text => details.editor.newName = text
    }

    Heading {
        text: KI18n.i18nc("@label:textbox the tag that puts photos in the album", "Album Tag")
    }

    DetailField {
        objectName: "albumTagField"
        text: details.editor.newTag
        onTyped: text => details.editor.newTag = text
    }
}
