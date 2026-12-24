// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami

// While selecting, an empty circle on every tile: a click fills it. White, with a dark line around it: one of them
// stands out from any picture.
Rectangle {
    id: mark

    required property bool selected

    objectName: "selectionMark"
    width: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing
    height: width
    radius: width / 2
    color: selected ? Kirigami.Theme.highlightColor : Qt.rgba(0, 0, 0, 0.15)
    border.width: selected ? 0 : 2
    border.color: "white"

    Rectangle {
        anchors.fill: parent
        anchors.margins: -1
        visible: !mark.selected
        radius: width / 2
        color: "transparent"
        border.color: Qt.rgba(0, 0, 0, 0.6)
    }

    Kirigami.Icon {
        objectName: "selectionCheck"
        anchors.centerIn: parent
        visible: mark.selected
        width: Kirigami.Units.iconSizes.small
        height: width
        source: "checkmark"
        color: Kirigami.Theme.highlightedTextColor
    }
}
