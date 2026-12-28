// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// While an album is edited: the tag that puts photos in it, in place of the section that shows it
ColumnLayout {
    id: section

    required property AlbumEditor editor

    spacing: Kirigami.Units.smallSpacing

    Controls.Label {
        text: KI18n.i18nc("@label:textbox an album's tag", "Album tag")
        font.bold: true
    }

    Controls.TextField {
        objectName: "albumTagField"
        Layout.fillWidth: true
        Layout.bottomMargin: Kirigami.Units.smallSpacing
        text: section.editor.newTag
        enabled: !section.editor.busy
        onTextEdited: section.editor.newTag = text
        onAccepted: section.editor.save()
    }
}
