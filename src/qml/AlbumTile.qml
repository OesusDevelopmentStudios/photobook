// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

Item {
    id: tile

    required property int sourceRow  // its row in the model the grid shows
    required property url coverUrl
    required property url largeCoverUrl
    required property string tag
    required property string name
    required property int mediaCount

    property real thumbnailSize: 0
    property bool useLargeThumbnail: false

    signal openRequested(string tag)
    signal viewerRequested(int row)  // Alt+click
    signal menuRequested(int row, string tag)

    HoverHandler {
        id: hover
    }

    // Each handler takes only its modifiers.
    TapHandler {
        acceptedModifiers: Qt.NoModifier
        onTapped: tile.openRequested(tile.tag)
    }

    TapHandler {
        acceptedModifiers: Qt.AltModifier
        onTapped: tile.viewerRequested(tile.sourceRow)
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: tile.menuRequested(tile.sourceRow, tile.tag)
    }

    Rectangle {
        anchors.fill: parent
        visible: hover.hovered
        radius: Kirigami.Units.cornerRadius
        color: Qt.alpha(Kirigami.Theme.hoverColor, 0.3)
        border.color: Kirigami.Theme.hoverColor
        border.width: 1
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: width
            color: Kirigami.Theme.alternateBackgroundColor

            Image {
                anchors.fill: parent
                source: tile.useLargeThumbnail ? tile.largeCoverUrl : tile.coverUrl
                sourceSize: Qt.size(tile.thumbnailSize, tile.thumbnailSize)
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                smooth: true
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            text: tile.name
            elide: Text.ElideRight
        }

        Controls.Label {
            Layout.fillWidth: true
            text: KI18n.i18ncp("@info", "%1 item", "%1 items", tile.mediaCount)
            font: Kirigami.Theme.smallFont
            color: Kirigami.Theme.disabledTextColor
            elide: Text.ElideRight
        }
    }
}
