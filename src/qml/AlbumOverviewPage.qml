// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// One album's media in its own order, which dragging changes for everyone. Selecting works as in the library.
Kirigami.Page {
    id: page

    required property Library album
    required property LibraryView libraryView
    required property Connection connection
    required property ImageActions imageActions

    signal mediaOpenRequested(int row)  // the viewer, stepping through the album
    signal mediaCopyRequested(int row)
    signal mediaDownloadRequested(int row)  // with a selection, its videos
    signal mediaFolderRequested(int row)
    signal mediaDeleteRequested(int row)  // the window asks first

    // An item to select and scroll to once its page is in, e.g. the one the viewer showed; -1: none
    property int focusMediaId: -1

    // While a tile is dragged: where it goes (a row of the album, its count for the end), -1 otherwise
    property int dragRow: -1
    property int dropRow: -1
    property bool dragsSelection: false
    property real dragY: 0  // in the grid, for scrolling near its edges

    title: album.albumName
    padding: 0

    actions: [
        Kirigami.Action {
            icon.name: "list-remove"
            text: KI18n.i18nc("@action:intoolbar", "Remove from Album")
            visible: page.album.selecting
            enabled: page.album.selectedCount > 0 && !page.album.changingAlbum
            onTriggered: page.askToRemove(-1)  // with a selection, the row does not matter
        },
        Kirigami.Action {
            icon.name: "dialog-ok-apply"
            text: KI18n.i18nc("@action:intoolbar Stop selecting", "Done")
            visible: page.album.selecting
            onTriggered: page.album.stopSelecting()
        }
    ]

    function focusIfLoaded() {
        if (focusMediaId < 0) {
            return;
        }

        for (let row = 0; row < album.count; ++row) {
            if (album.mediaIdAt(row) === focusMediaId) {
                focusMediaId = -1;
                if (!album.isSelectedAt(row)) {
                    album.toggleSelected(row);
                }
                grid.positionViewAtIndex(row, GridView.Center);
                return;
            }
        }

        album.loadMore();  // not in the pages so far; nothing once all are in
    }

    Connections {
        target: page.album

        function onCountChanged() {
            page.focusIfLoaded();
        }
    }

    function askToRemove(row: int) {
        removeDialog.row = row;
        removeDialog.count = album.chosenCount(row);
        removeDialog.open();
    }

    // Left half of a tile: before it; right half: after it. Below the last tile: the end.
    function dropRowAt(position: point): int {
        const row = grid.indexAt(position.x, position.y);
        if (row < 0) {
            return album.count;
        }

        const left = position.x - (row % grid.columns) * grid.cellWidth;
        return left < grid.cellWidth / 2 ? row : row + 1;
    }

    function startDrag(row: int) {
        dragRow = row;
        dragsSelection = album.isSelectedAt(row);
        dropRow = row;
    }

    function moveDrag(position: point) {
        dropRow = dropRowAt(position);
        dragY = position.y - grid.contentY;
    }

    function endDrag() {
        if (dragRow >= 0 && dropRow >= 0) {
            album.moveChosenMedia(dragRow, dropRow);
        }

        dragRow = -1;
        dropRow = -1;
    }

    Kirigami.PromptDialog {
        id: removeDialog

        objectName: "removeDialog"

        property int row: -1
        property int count: 0

        title: KI18n.i18ncp("@title:window %2 is an album's name", "Remove %1 File from “%2”?",
                            "Remove %1 Files from “%2”?", count, page.album.albumName)
        subtitle: KI18n.i18ncp("@info", "It stays in the library.", "They stay in the library.", count)
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: [
            Kirigami.Action {
                icon.name: "list-remove"
                text: KI18n.i18nc("@action:button", "Remove")
                onTriggered: {
                    page.album.removeChosenFromAlbum(removeDialog.row);
                    removeDialog.close();
                }
            }
        ]
    }

    GridView {
        id: grid

        objectName: "albumGrid"

        readonly property real tileWidth: page.libraryView.tileSize * Kirigami.Units.gridUnit
        readonly property int columns: Math.max(1, Math.floor(width / tileWidth))
        readonly property real thumbnailSize: tileWidth - Kirigami.Units.smallSpacing * 2  // the tile's padding
        readonly property bool largeThumbnails:
            page.libraryView.needsLargeThumbnail(thumbnailSize * Screen.devicePixelRatio)

        anchors.fill: parent
        anchors.leftMargin: Kirigami.Units.smallSpacing
        anchors.rightMargin: Kirigami.Units.smallSpacing
        topMargin: Kirigami.Units.smallSpacing
        bottomMargin: Kirigami.Units.smallSpacing
        model: page.album
        clip: true
        cellWidth: width / columns
        cellHeight: cellWidth
        // Kept while dragged: a tile scrolled out of reach would end its drag.
        cacheBuffer: height * 4
        reuseItems: false

        Controls.ScrollBar.vertical: Controls.ScrollBar {}

        onContentYChanged: {
            if (contentY + height * 3 > contentHeight) {
                page.album.loadMore();
            }
        }

        WheelHandler {
            target: null
            acceptedModifiers: Qt.ControlModifier
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: event => page.libraryView.resizeTilesBySteps(event.angleDelta.y / 120)  // 120: one notch
        }

        delegate: LibraryTile {
            id: albumTile

            width: grid.cellWidth
            height: grid.cellHeight
            thumbnailSize: grid.thumbnailSize
            useLargeThumbnail: grid.largeThumbnails
            selecting: page.album.selecting
            reorderable: !page.album.changingAlbum
            opacity: page.dragRow >= 0 && (index === page.dragRow || (page.dragsSelection && selected)) ? 0.4 : 1
            onOpenRequested: row => page.mediaOpenRequested(row)
            onSelectionToggled: row => page.album.toggleSelected(row)
            onRangeSelected: (row, addToSelection) => page.album.selectRange(row, addToSelection)
            onMenuRequested: row => tileMenu.popupFor(row, albumTile.isVideo)
            onReorderStarted: row => page.startDrag(row)
            onReorderMoved: (row, position) => page.moveDrag(albumTile.mapToItem(grid.contentItem, position))
            onReorderEnded: page.endDrag()
        }

        // Where the dragged media go: a bar before that tile, or after the last one
        Rectangle {
            objectName: "dropMarker"

            readonly property int row: Math.max(0, page.dropRow)

            parent: grid.contentItem
            visible: page.dragRow >= 0
            x: (row % grid.columns) * grid.cellWidth - width / 2
            y: Math.floor(row / grid.columns) * grid.cellHeight
            width: Kirigami.Units.smallSpacing
            height: grid.cellHeight
            radius: width / 2
            color: Kirigami.Theme.highlightColor
        }

        // Near the top or bottom while dragging: the grid scrolls on.
        Timer {
            interval: 30
            repeat: true
            running: page.dragRow >= 0 && (page.dragY < grid.cellHeight / 3 || page.dragY > grid.height - grid.cellHeight / 3)
            onTriggered: {
                const step = page.dragY < grid.cellHeight / 3 ? -grid.cellHeight / 8 : grid.cellHeight / 8;
                grid.contentY = Math.max(grid.originY - grid.topMargin,
                                         Math.min(grid.contentY + step, grid.contentHeight - grid.height + grid.originY));
            }
        }
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: grid.count === 0 && !page.album.loading
        text: page.album.errorMessage.length > 0 ? page.album.errorMessage
                                                  : KI18n.i18nc("@info", "This album is empty.")
    }

    MediaTileMenu {
        id: tileMenu

        objectName: "tileMenu"
        library: page.album
        connection: page.connection
        imageActions: page.imageActions
        inAlbum: true
        onOpenRequested: row => page.mediaOpenRequested(row)
        onCopyRequested: row => page.mediaCopyRequested(row)
        onDownloadRequested: row => page.mediaDownloadRequested(row)
        onFolderRequested: row => page.mediaFolderRequested(row)
        onRemoveFromAlbumRequested: row => page.askToRemove(row)
        onDeleteRequested: row => page.mediaDeleteRequested(row)
    }
}
