// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// A suggestion's line: the tag, its owner dimmed in brackets ('@' is only for typing), and how many have it.
RowLayout {
    id: content

    required property string text  // as it would be typed, e.g. "hero@sample_studio"
    required property string owner  // e.g. "sample_studio"; empty if none
    required property int mediaCount  // -1: not known, e.g. for an owner just typed

    spacing: Kirigami.Units.largeSpacing

    Controls.Label {
        objectName: "suggestionName"
        Layout.fillWidth: true
        // A long name gives way, the owner stays beside it. Rounded up: a layout rounds down, which would cut the name.
        Layout.maximumWidth: Math.ceil(implicitWidth)
        text: content.owner === "" ? content.text : content.text.slice(0, -(content.owner.length + 1))
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }

    Controls.Label {
        objectName: "suggestionOwner"
        visible: content.owner !== ""
        text: "(" + content.owner + ")"
        textFormat: Text.PlainText
        color: Kirigami.Theme.disabledTextColor
    }

    Item {
        Layout.fillWidth: true
    }

    Controls.Label {
        objectName: "suggestionCount"
        visible: content.mediaCount >= 0
        text: content.mediaCount
        color: Kirigami.Theme.disabledTextColor
    }
}
