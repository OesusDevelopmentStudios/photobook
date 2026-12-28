// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// On a thumbnail, e.g. a video's length. Dark, so it reads over any picture.
Rectangle {
    id: badge

    required property string iconName
    required property string text

    width: content.implicitWidth + Kirigami.Units.smallSpacing * 2
    height: content.implicitHeight + Kirigami.Units.smallSpacing
    radius: height / 2
    color: Qt.rgba(0, 0, 0, 0.6)

    Accessible.role: Accessible.StaticText
    Accessible.name: text

    RowLayout {
        id: content

        anchors.centerIn: parent
        spacing: Kirigami.Units.smallSpacing / 2

        Kirigami.Icon {
            Layout.preferredWidth: Kirigami.Units.iconSizes.small
            Layout.preferredHeight: Kirigami.Units.iconSizes.small
            source: badge.iconName
            color: "white"
            isMask: true
        }

        Controls.Label {
            text: badge.text
            color: "white"
            font: Kirigami.Theme.smallFont
        }
    }
}
