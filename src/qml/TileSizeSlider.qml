// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// A sidebar's section for the size of the grid's tiles
ColumnLayout {
    id: section

    required property LibraryView libraryView

    // A request: the page resizes the tiles and keeps its place in the grid.
    signal sizeRequested(int gridUnits)

    spacing: Kirigami.Units.smallSpacing

    Kirigami.Heading {
        Layout.topMargin: Kirigami.Units.largeSpacing
        level: 4
        text: KI18n.i18nc("@title:group", "Tile Size")
    }

    Controls.Slider {
        Layout.fillWidth: true
        from: section.libraryView.minimumTileSize
        to: section.libraryView.maximumTileSize
        stepSize: 1
        snapMode: Controls.Slider.SnapAlways
        value: section.libraryView.tileSize
        onMoved: section.sizeRequested(value)
    }
}
