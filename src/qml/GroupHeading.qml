// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// A group's name in a grid, e.g. a year, then a line to the right edge
RowLayout {
    property alias text: name.text

    spacing: Kirigami.Units.largeSpacing

    Kirigami.Heading {
        id: name

        textFormat: Text.PlainText
        level: 3
        type: Kirigami.Heading.Type.Primary
    }

    Kirigami.Separator {
        Layout.fillWidth: true
    }
}
