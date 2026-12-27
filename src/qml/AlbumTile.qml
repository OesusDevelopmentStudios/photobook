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
    required property bool selected

    property bool selecting: false
    property real thumbnailSize: 0
    property bool useLargeThumbnail: false

    signal openRequested(string tag)
    signal viewerRequested(int row)  // Alt+click
    signal selectionToggled(int row)
    signal rangeSelected(int row, bool addToSelection)
    signal menuRequested(int row, string tag)

    HoverHandler {
        id: hover
    }

    // Each handler takes only its modifiers.
    TapHandler {
        acceptedModifiers: Qt.NoModifier
        onTapped: tile.selecting ? tile.selectionToggled(tile.sourceRow) : tile.openRequested(tile.tag)
    }

    TapHandler {
        acceptedModifiers: Qt.ControlModifier
        onTapped: tile.selectionToggled(tile.sourceRow)
    }

    TapHandler {
        acceptedModifiers: Qt.ShiftModifier
        onTapped: tile.rangeSelected(tile.sourceRow, false)
    }

    TapHandler {
        acceptedModifiers: Qt.ControlModifier | Qt.ShiftModifier
        onTapped: tile.rangeSelected(tile.sourceRow, true)
    }

    // While selecting, a click only selects. The menu has nothing to offer then: all in it opens the album.
    TapHandler {
        enabled: !tile.selecting
        acceptedModifiers: Qt.AltModifier
        onTapped: tile.viewerRequested(tile.sourceRow)
    }

    TapHandler {
        enabled: !tile.selecting
        acceptedButtons: Qt.RightButton
        onTapped: tile.menuRequested(tile.sourceRow, tile.tag)
    }

    // As a photo's
    Rectangle {
        objectName: "tileFrame"
        anchors.fill: parent
        visible: hover.hovered || tile.selected
        radius: Kirigami.Units.cornerRadius
        color: tile.selected ? Qt.alpha(Kirigami.Theme.highlightColor, 0.5) : Qt.alpha(Kirigami.Theme.hoverColor, 0.3)
        border.color: tile.selected ? Kirigami.Theme.highlightColor : Kirigami.Theme.hoverColor
        border.width: tile.selected ? 2 : 1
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

            Rectangle {
                anchors.fill: parent
                visible: tile.selected
                color: Qt.alpha(Kirigami.Theme.highlightColor, 0.25)
            }

            SelectionMark {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.margins: Kirigami.Units.smallSpacing
                visible: tile.selecting || tile.selected
                selected: tile.selected
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            text: tile.name
            textFormat: Text.PlainText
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
