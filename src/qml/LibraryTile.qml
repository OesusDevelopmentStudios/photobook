// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// Kept light, as many are made while scrolling: details only while hovered, the menu is the grid's.
Item {
    id: tile

    required property int sourceRow  // its row in the model the grid shows
    required property url thumbnailUrl
    required property url largeThumbnailUrl
    required property string fileName
    required property date takenAt
    required property int mediaWidth
    required property int mediaHeight
    required property bool selected
    required property bool isVideo
    required property string durationText
    property bool selecting: false
    property bool highlighted: false  // e.g. the item the viewer showed: a border, not a selection

    // Decoded at the chosen size, not the stretched one, so resizing the window does not reload every thumbnail.
    property real thumbnailSize: 0
    property bool useLargeThumbnail: false  // the small one would look blurry
    // In the Album Overview: dragged, it moves within the album instead of scrolling the grid.
    property bool reorderable: false
    // There, while the album is edited: a little smaller on every side, as something to pick up
    property real inset: 0
    // While its item is dragged there: an empty, dashed place where the dragged items will land
    property bool placeholder: false

    // The grid counts on this being smallSpacing.
    readonly property real padding: Kirigami.Units.smallSpacing
    property alias cursorShape: hover.cursorShape

    Behavior on inset {
        NumberAnimation {
            duration: Kirigami.Units.shortDuration
            easing.type: Easing.OutCubic
        }
    }

    signal openRequested(int row)
    signal selectionToggled(int row)
    signal rangeSelected(int row, bool addToSelection)
    signal menuRequested(int row)
    signal reorderStarted(int row)
    signal reorderMoved(point scenePosition)  // the tile itself moves while dragged
    signal reorderEnded()

    HoverHandler {
        id: hover
    }

    DragHandler {
        id: reorderDrag

        enabled: tile.reorderable
        target: null
        cursorShape: Qt.ClosedHandCursor
        acceptedButtons: Qt.LeftButton
        grabPermissions: PointerHandler.TakeOverForbidden  // or the grid would take it for scrolling
        onActiveChanged: active ? tile.reorderStarted(tile.sourceRow) : tile.reorderEnded()
        onCentroidChanged: {
            if (active) {
                tile.reorderMoved(centroid.scenePosition);
            }
        }
    }

    // Taps, not the start of a scroll: the grid takes over a drag. Each handler takes only its modifiers.
    TapHandler {
        acceptedModifiers: Qt.NoModifier
        onTapped: tile.selecting ? tile.selectionToggled(tile.sourceRow) : tile.openRequested(tile.sourceRow)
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

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: tile.menuRequested(tile.sourceRow)
    }

    // As Breeze highlights a hovered or a selected item in a list
    Rectangle {
        objectName: "tileFrame"
        anchors.fill: parent
        anchors.margins: tile.inset
        visible: hover.hovered || tile.selected || tile.highlighted
        radius: Kirigami.Units.cornerRadius
        color: tile.selected ? Qt.alpha(Kirigami.Theme.highlightColor, 0.5)
                             : tile.highlighted ? "transparent" : Qt.alpha(Kirigami.Theme.hoverColor, 0.3)
        border.color: tile.selected || tile.highlighted ? Kirigami.Theme.highlightColor : Kirigami.Theme.hoverColor
        border.width: tile.selected || tile.highlighted ? 2 : 1
    }

    Rectangle {
        id: frame

        objectName: "thumbnailFrame"
        anchors.fill: parent
        anchors.margins: tile.padding + tile.inset
        color: Kirigami.Theme.alternateBackgroundColor

        // No clip needed: a cropped image stays inside its own bounds.
        Image {
            anchors.fill: parent
            source: tile.useLargeThumbnail ? tile.largeThumbnailUrl : tile.thumbnailUrl
            sourceSize: Qt.size(tile.thumbnailSize, tile.thumbnailSize)  // keeps memory low with large thumbnails
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            smooth: true
        }
    }

    // Selected: tinted, so a selection reads at a glance next to a hovered tile
    Rectangle {
        anchors.fill: frame
        visible: tile.selected
        color: Qt.alpha(Kirigami.Theme.highlightColor, 0.25)
    }

    // While selecting, an empty circle on every tile: a click fills it. White, with a dark line around it: one of them
    // stands out from any picture.
    Rectangle {
        objectName: "selectionMark"
        anchors.top: frame.top
        anchors.left: frame.left
        anchors.margins: Kirigami.Units.smallSpacing
        width: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing
        height: width
        radius: width / 2
        visible: tile.selecting || tile.selected
        color: tile.selected ? Kirigami.Theme.highlightColor : Qt.rgba(0, 0, 0, 0.15)
        border.width: tile.selected ? 0 : 2
        border.color: "white"

        Rectangle {
            anchors.fill: parent
            anchors.margins: -1
            visible: !tile.selected
            radius: width / 2
            color: "transparent"
            border.color: Qt.rgba(0, 0, 0, 0.6)
        }

        Kirigami.Icon {
            objectName: "selectionCheck"
            anchors.centerIn: parent
            visible: tile.selected
            width: Kirigami.Units.iconSizes.small
            height: width
            source: "checkmark"
            color: Kirigami.Theme.highlightedTextColor
        }
    }

    // In the corner the hover details leave free; dark so it reads over any picture.
    Rectangle {
        objectName: "videoBadge"
        anchors.top: frame.top
        anchors.right: frame.right
        anchors.margins: Kirigami.Units.smallSpacing
        visible: tile.isVideo
        width: badgeContent.implicitWidth + Kirigami.Units.smallSpacing * 2
        height: badgeContent.implicitHeight + Kirigami.Units.smallSpacing
        radius: height / 2
        color: Qt.rgba(0, 0, 0, 0.6)

        Accessible.role: Accessible.StaticText
        Accessible.name: KI18n.i18nc("@info:tooltip %1 is a duration such as 3:42", "Video, %1", tile.durationText)

        RowLayout {
            id: badgeContent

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
                text: tile.durationText
                color: "white"
                font: Kirigami.Theme.smallFont
            }
        }
    }

    Loader {
        anchors.fill: parent
        anchors.margins: tile.inset
        active: tile.placeholder
        z: 1  // over the thumbnail and the hover details

        sourceComponent: Rectangle {
            color: Kirigami.Theme.backgroundColor

            Shape {
                id: outline

                anchors.fill: parent
                anchors.margins: tile.padding

                ShapePath {
                    strokeColor: Kirigami.Theme.highlightColor
                    strokeWidth: 2
                    strokeStyle: ShapePath.DashLine
                    dashPattern: [3, 3]
                    fillColor: Qt.alpha(Kirigami.Theme.highlightColor, 0.1)

                    PathRectangle {
                        x: 1
                        y: 1
                        width: outline.width - 2
                        height: outline.height - 2
                        radius: Kirigami.Units.cornerRadius
                    }
                }
            }
        }
    }

    Loader {
        anchors.left: frame.left
        anchors.right: frame.right
        anchors.bottom: frame.bottom
        active: hover.hovered

        sourceComponent: Rectangle {
            implicitHeight: details.implicitHeight + Kirigami.Units.smallSpacing * 2
            color: Qt.alpha(Kirigami.Theme.backgroundColor, 0.8)

            ColumnLayout {
                id: details

                anchors.fill: parent
                anchors.margins: Kirigami.Units.smallSpacing
                spacing: 0

                Controls.Label {
                    Layout.fillWidth: true
                    text: tile.fileName
                    elide: Text.ElideMiddle  // keeps the file's extension in view
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: KI18n.i18nc("@info %1 is the date taken, %2 × %3 the size in pixels", "%1 · %2 × %3",
                                      tile.takenAt.toLocaleDateString(Qt.locale(), Locale.ShortFormat),
                                      tile.mediaWidth, tile.mediaHeight)
                    font: Kirigami.Theme.smallFont
                    elide: Text.ElideRight
                }
            }
        }
    }
}
