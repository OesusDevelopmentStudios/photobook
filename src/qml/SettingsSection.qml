// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// A titled group of settings: a heading and a line, then its settings one under another, each as wide as the group.
// Plain layouts rather than Kirigami's FormLayout, which lays out a frame late while the window is resized and can
// spill its fields over the right edge with large fonts.
ColumnLayout {
    id: section

    required property string title
    default property alias settings: body.data

    Layout.fillWidth: true
    spacing: Kirigami.Units.smallSpacing

    Kirigami.Heading {
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing
        level: 4
        text: section.title
        wrapMode: Text.Wrap
    }

    Kirigami.Separator {
        Layout.fillWidth: true
    }

    ColumnLayout {
        id: body

        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.largeSpacing
    }
}
