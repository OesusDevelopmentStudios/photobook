// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// On a video's thumbnail: its length. Dark, so it reads over any picture.
Rectangle {
    id: badge

    required property string durationText

    objectName: "videoBadge"
    width: content.implicitWidth + Kirigami.Units.smallSpacing * 2
    height: content.implicitHeight + Kirigami.Units.smallSpacing
    radius: height / 2
    color: Qt.rgba(0, 0, 0, 0.6)

    Accessible.role: Accessible.StaticText
    Accessible.name: KI18n.i18nc("@info:tooltip %1 is a duration such as 3:42", "Video, %1", badge.durationText)

    RowLayout {
        id: content

        anchors.centerIn: parent
        spacing: Kirigami.Units.smallSpacing / 2

        Kirigami.Icon {
            Layout.preferredWidth: Kirigami.Units.iconSizes.small
            Layout.preferredHeight: Kirigami.Units.iconSizes.small
            source: "media-playback-start"
            color: "white"
            isMask: true
        }

        Controls.Label {
            text: badge.durationText
            color: "white"
            font: Kirigami.Theme.smallFont
        }
    }
}
