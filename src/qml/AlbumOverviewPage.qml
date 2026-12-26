// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// One album's media in its own order, and the album itself in the sidebar. Only in edit mode a click selects and
// dragging changes the order for everyone, at once; otherwise a click opens the viewer, so nothing moves by accident.
// The album's name, tag, rating and tags are edited in the same mode, and saved together. While dragging, the grid makes
// room where the items will land; a drop on the details bar, or Escape, puts them back.
Kirigami.Page {
    id: page

    required property Library album
    required property AlbumEditor albumEditor
    required property TagPaneLayout tagPaneLayout
    required property SidebarWidth tagPaneWidth
    required property LibraryView libraryView
    required property Connection connection
    required property MediaActions mediaActions

    signal mediaOpenRequested(int row)  // the viewer, stepping through the album
    signal mediaCopyRequested(int row)
    signal mediaDownloadRequested(int row)  // with a selection, its videos
    signal mediaFolderRequested(int row)
    signal mediaDeleteRequested(int row)  // the window asks first
    signal leaveRequested()  // the window asks first about unsaved changes to the album
    signal albumSearchRequested(string text)  // a click on one of the album's tags: the albums that have it

    onBackRequested: event => {
        if (albumEditor.hasChanges) {
            event.accepted = true;  // the page stays until they are saved or dropped
            leaveRequested();
        }
    }

    // An item to highlight and scroll to once its page is in, e.g. the one the viewer showed, until anything is clicked
    // or edited; -1: none
    property int highlightMediaId: -1
    property bool highlightShown: false

    // While tiles are dragged: the dragged item stands in the grid as the place where they will land (see Library).
    readonly property bool moving: album.movingMediaId >= 0
    property point dragScenePosition
    property bool overCancel: false  // over the details bar, where a drop cancels
    property list<url> dragThumbnails

    title: albumEditor.albumName || album.albumName.replace(/_/g, " ")  // until it is loaded, the tag as its chip shows it
    padding: 0

    // While editing, the name is changed where it stands.
    titleDelegate: RowLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: nameField.visible ? Kirigami.Units.gridUnit * 8 : 0
        Layout.maximumWidth: nameField.visible ? Kirigami.Units.gridUnit * 30 : implicitWidth

        Kirigami.Heading {
            id: heading

            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.maximumWidth: Math.ceil(implicitWidth)
            visible: !nameField.visible
            text: page.title
            maximumLineCount: 1
            elide: Text.ElideRight
            textFormat: Text.PlainText
        }

        Controls.TextField {
            id: nameField

            objectName: "albumNameField"
            Layout.fillWidth: true
            visible: page.albumEditor.editing
            enabled: !page.albumEditor.busy
            font: heading.font
            text: page.albumEditor.newName
            Accessible.name: KI18n.i18nc("@label:textbox of an album", "Name")
            onTextEdited: page.albumEditor.newName = text
            onAccepted: page.albumEditor.save()
        }
    }

    // The viewer browses the same list.
    Component.onDestruction: {
        album.stopSelecting();
        albumEditor.cancel();
    }

    function startEditing() {
        highlightMediaId = -1;
        album.startSelecting();
        albumEditor.startEditing();
    }

    // Saves the album if it was changed; a refused change keeps the mode.
    function finishEditing() {
        if (albumEditor.editing) {
            albumEditor.save();
        } else {
            album.stopSelecting();
        }
    }

    Connections {
        target: page.albumEditor

        function onEditingChanged() {
            if (!page.albumEditor.editing) {
                page.album.stopSelecting();
            }
        }
    }

    actions: [
        Kirigami.Action {
            icon.name: "document-edit"
            text: KI18n.i18nc("@action:intoolbar an album: its details, and its items' order", "Edit")
            displayHint: Kirigami.DisplayHint.KeepVisible
            visible: !page.album.selecting
            onTriggered: page.startEditing()
        },
        Kirigami.Action {
            icon.name: "list-remove"
            text: KI18n.i18nc("@action:intoolbar", "Remove from Album")
            visible: page.album.selecting
            enabled: page.album.selectedCount > 0 && !page.album.tooManySelected && !page.album.changingAlbum
            onTriggered: page.askToRemove(-1)  // with a selection, the row does not matter
        },
        Kirigami.Action {
            icon.name: "dialog-ok-apply"
            text: page.albumEditor.hasChanges ? KI18n.i18nc("@action:intoolbar Save the changes to the album", "Save")
                                              : KI18n.i18nc("@action:intoolbar Stop editing", "Done")
            displayHint: Kirigami.DisplayHint.KeepVisible
            visible: page.album.selecting
            enabled: !page.albumEditor.busy
            onTriggered: page.finishEditing()
        },
        Kirigami.Action {
            icon.name: "dialog-cancel"
            text: KI18n.i18nc("@action:intoolbar Drop the changes to the album", "Cancel")
            displayHint: Kirigami.DisplayHint.KeepVisible
            visible: page.album.selecting && page.albumEditor.hasChanges
            enabled: !page.albumEditor.busy
            onTriggered: page.albumEditor.cancel()
        }
    ]

    // The whole album is loaded, for its details; the highlighted item is scrolled to once it is in.
    function takePage() {
        if (highlightMediaId >= 0 && !highlightShown) {
            for (let row = 0; row < album.count; ++row) {
                if (album.mediaIdAt(row) === highlightMediaId) {
                    highlightShown = true;
                    grid.positionViewAtIndex(row, GridView.Center);
                    break;
                }
            }
        }

        album.loadMore();  // nothing once all are in
    }

    Connections {
        target: page.album

        function onCountChanged() {
            page.takePage();
        }
    }

    // E.g. "24 items · 20 photos, 4 videos · 14 Jul – 2 Aug 2019"
    function details(): string {
        const parts = [];
        if (album.imageCount > 0 && album.videoCount > 0) {
            parts.push(KI18n.i18ncp("@info", "%1 item", "%1 items", album.count));
            parts.push(KI18n.i18nc("@info %1 and %2 are counts", "%1, %2",
                                   KI18n.i18ncp("@info", "%1 photo", "%1 photos", album.imageCount),
                                   KI18n.i18ncp("@info", "%1 video", "%1 videos", album.videoCount)));
        } else if (album.videoCount > 0) {
            parts.push(KI18n.i18ncp("@info", "%1 video", "%1 videos", album.videoCount));
        } else {
            parts.push(KI18n.i18ncp("@info", "%1 photo", "%1 photos", album.imageCount));
        }

        const range = dateRange(album.firstTakenAt, album.lastTakenAt);
        if (range.length > 0) {
            parts.push(range);
        }

        return parts.join(" · ");
    }

    function dateRange(first: date, last: date): string {
        if (isNaN(first.getTime())) {
            return "";
        }

        const locale = Qt.locale();
        const lastText = locale.toString(last, "d MMM yyyy");
        if (first.toDateString() === last.toDateString()) {
            return lastText;
        }

        const firstFormat = first.getFullYear() === last.getFullYear() ? "d MMM" : "d MMM yyyy";
        return KI18n.i18nc("@info a range of dates", "%1 – %2", locale.toString(first, firstFormat), lastText);
    }

    function askToRemove(row: int) {
        removeDialog.row = row;
        removeDialog.count = album.chosenCount(row);
        removeDialog.open();
    }

    function startDrag(row: int) {
        if (album.startMove(row)) {
            dragThumbnails = album.movingThumbnailUrls(3);
        }
    }

    function moveDrag(scenePosition: point) {
        dragScenePosition = scenePosition;
        placeDragged();
    }

    // The place takes the cell under the pointer, so the tiles between slide aside; past the last tile it goes last.
    // Cells, not tiles, decide: tiles sliding aside are not where they will be.
    function placeDragged() {
        if (!moving) {
            return;
        }

        overCancel = detailsBar.contains(detailsBar.mapFromItem(null, dragScenePosition));
        const inGrid = grid.mapFromItem(null, dragScenePosition);
        if (overCancel || !grid.contains(inGrid)) {
            return;  // e.g. over the toolbar
        }

        const inContent = grid.contentItem.mapFromItem(null, dragScenePosition);
        const column = Math.min(Math.floor(inContent.x / grid.cellWidth), grid.columns - 1);
        const row = Math.floor(inContent.y / grid.cellHeight);
        album.previewMove(row * grid.columns + column);
    }

    function endDrag() {
        if (overCancel) {
            album.cancelMove();
        } else {
            album.finishMove();  // nothing after Escape
        }

        overCancel = false;
    }

    Shortcut {
        sequences: [StandardKey.Cancel]
        enabled: page.moving
        onActivated: {
            page.album.cancelMove();
            page.overCancel = false;
        }
    }

    Kirigami.PromptDialog {
        id: removeDialog

        objectName: "removeDialog"

        property int row: -1
        property int count: 0

        title: KI18n.i18ncp("@title:window %2 is an album's name", "Remove %1 File from “%2”?",
                            "Remove %1 Files from “%2”?", count, page.title)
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

    TagPane {
        id: sidebar

        objectName: "albumSidebar"
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        width: sidebarEdge.shownWidth
        visible: page.albumEditor.editing || (page.tagPaneLayout.open && page.albumEditor.canEdit)
        tagEditor: page.albumEditor
        layout: page.tagPaneLayout
        editDetails: AlbumTagField {
            editor: page.albumEditor
        }
        withButtons: false
        plainNamespaces: ["album"]  // itself
        headings: ({album: KI18n.i18nc("@title the tag that puts photos in an album", "Album tag")})
        plainGeneralSearch: false
        onTagSearchRequested: text => page.albumSearchRequested(text)
    }

    SidebarEdge {
        id: sidebarEdge

        sidebarWidth: page.tagPaneWidth
        availableWidth: page.width
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: sidebar.right
        visible: sidebar.visible
    }

    TileGrid {
        id: grid

        objectName: "albumGrid"
        libraryView: page.libraryView
        edgesFade: false  // the details bar is there
        anchors.fill: parent
        anchors.leftMargin: sidebar.visible ? sidebar.width + sidebarEdge.width : 0
        bottomMargin: Kirigami.Units.smallSpacing + detailsBar.height  // the last row above it
        model: page.album
        // Kept while dragged: a tile scrolled out of reach would end its drag.
        cacheBuffer: height * 4
        reuseItems: false

        // Tiles slide aside to make room, and back
        displaced: Transition {
            NumberAnimation {
                properties: "x,y"
                duration: Kirigami.Units.shortDuration
                easing.type: Easing.OutCubic
            }
        }
        move: Transition {
            NumberAnimation {
                properties: "x,y"
                duration: Kirigami.Units.shortDuration
                easing.type: Easing.OutCubic
            }
        }

        onContentYChanged: {
            if (contentY + height * 3 > contentHeight) {
                page.album.loadMore();
            }
        }

        delegate: LibraryTile {
            id: albumTile

            required property int index

            sourceRow: index
            width: grid.cellWidth
            height: grid.cellHeight
            thumbnailSize: grid.thumbnailSize
            useLargeThumbnail: grid.largeThumbnails
            selecting: page.album.selecting
            reorderable: page.album.selecting && !page.album.changingAlbum
            inset: page.album.selecting ? Kirigami.Units.largeSpacing : 0
            // A hand to show it can be grabbed, closed while one is
            cursorShape: page.moving ? Qt.ClosedHandCursor : page.album.selecting ? Qt.OpenHandCursor : Qt.ArrowCursor
            highlighted: page.highlightMediaId >= 0 && page.album.mediaIdAt(index) === page.highlightMediaId
            placeholder: page.moving && page.album.mediaIdAt(index) === page.album.movingMediaId
            onOpenRequested: row => page.mediaOpenRequested(row)
            // Only in edit mode: a Ctrl or Shift click does not start it.
            onSelectionToggled: row => {
                if (page.album.selecting) {
                    page.album.toggleSelected(row);
                }
            }
            onRangeSelected: (row, addToSelection) => {
                if (page.album.selecting) {
                    page.album.selectRange(row, addToSelection);
                }
            }
            onMenuRequested: row => tileMenu.popupFor(row, albumTile.isVideo)
            onReorderStarted: row => page.startDrag(row)
            onReorderMoved: scenePosition => page.moveDrag(scenePosition)
            onReorderEnded: page.endDrag()
        }

        // Near the top or bottom while dragging (above the details bar, where a drop cancels): the grid scrolls on.
        Timer {
            readonly property real pointerY: page.moving ? grid.mapFromItem(null, page.dragScenePosition).y : 0
            readonly property real edge: grid.cellHeight / 3
            readonly property bool nearTop: pointerY < edge
            readonly property bool nearBottom: pointerY > grid.height - detailsBar.height - edge && !page.overCancel

            interval: 30
            repeat: true
            running: page.moving && (nearTop || nearBottom)
            onTriggered: {
                const step = nearTop ? -grid.cellHeight / 8 : grid.cellHeight / 8;
                grid.contentY = Math.max(grid.originY - grid.topMargin,
                                         Math.min(grid.contentY + step, grid.contentHeight - grid.height + grid.originY));
                page.placeDragged();
            }
        }
    }

    // Over the grid, see-through, so the tiles scroll on beneath it; the tags' button as in the viewer's footer
    Rectangle {
        id: detailsBar

        anchors.left: grid.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: tagsButton.implicitHeight + Kirigami.Units.smallSpacing * 2
        color: page.overCancel ? Qt.alpha(Kirigami.Theme.highlightColor, 0.4) : Qt.alpha(Kirigami.Theme.backgroundColor, 0.8)

        IconButton {
            id: tagsButton

            objectName: "albumTagsToggle"
            anchors.left: parent.left
            anchors.leftMargin: Kirigami.Units.largeSpacing
            anchors.verticalCenter: parent.verticalCenter
            visible: page.albumEditor.canEdit && !page.moving
            enabled: !page.albumEditor.editing  // the tags are edited in the sidebar
            icon.name: "tag"
            text: KI18n.i18nc("@action:button", "Show Tags")
            checkable: true
            checked: page.tagPaneLayout.open
            onToggled: page.tagPaneLayout.open = checked
        }

        Row {
            anchors.centerIn: parent
            spacing: Kirigami.Units.smallSpacing
            visible: page.moving || (page.album.allLoaded && page.album.count > 0)

            Kirigami.Icon {
                id: cancelIcon

                objectName: "cancelMoveIcon"
                anchors.verticalCenter: parent.verticalCenter
                width: Kirigami.Units.iconSizes.small
                height: width
                visible: page.moving
                source: "dialog-cancel"
            }

            Controls.Label {
                id: detailsLabel

                objectName: "albumDetails"
                anchors.verticalCenter: parent.verticalCenter
                text: page.moving ? KI18n.i18nc("@action A drop on this bar puts the dragged items back", "Cancel")
                                  : page.details()
            }
        }
    }

    // What is dragged, as miniatures beside the pointer (below and right of it, so the pointer stays in view and the
    // place it opens is not hidden; on the other side near the page's edge): up to three thumbnails in a pile, and
    // how many there are
    Item {
        id: dragStack

        objectName: "dragStack"

        readonly property real size: Kirigami.Units.gridUnit * 3
        readonly property point position: page.mapFromItem(null, page.dragScenePosition)
        readonly property real gap: Kirigami.Units.gridUnit
        readonly property real reach: gap + size + Kirigami.Units.gridUnit  // with the pile's spread and the badge

        // In the page, over the grid and the details bar. Not in the window's overlay: a page pushed onto the stack has
        // no window yet when it is made, so it would find none.
        visible: page.moving
        x: position.x + reach > page.width ? position.x - gap - size : position.x + gap
        y: position.y + reach > page.height ? position.y - gap - size : position.y + gap
        width: size
        height: size
        opacity: page.overCancel ? 0.5 : 0.9

        Repeater {
            model: page.dragThumbnails

            delegate: Rectangle {
                required property url modelData
                required property int index

                width: dragStack.size
                height: dragStack.size
                x: index * Kirigami.Units.smallSpacing
                y: index * Kirigami.Units.smallSpacing
                z: -index  // the dragged item on top
                rotation: [0, 5, -4][index]
                color: Kirigami.Theme.alternateBackgroundColor
                border.color: Kirigami.Theme.backgroundColor
                border.width: 2

                Image {
                    anchors.fill: parent
                    anchors.margins: parent.border.width
                    source: parent.modelData
                    sourceSize: Qt.size(dragStack.size, dragStack.size)
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                }
            }
        }

        Rectangle {
            objectName: "dragCount"
            anchors.horizontalCenter: parent.right
            anchors.verticalCenter: parent.top
            visible: page.album.movingCount > 1
            width: Math.max(height, countLabel.implicitWidth + Kirigami.Units.smallSpacing * 2)
            height: countLabel.implicitHeight + Kirigami.Units.smallSpacing
            radius: height / 2
            color: Kirigami.Theme.highlightColor

            Controls.Label {
                id: countLabel

                anchors.centerIn: parent
                text: page.album.movingCount
                color: Kirigami.Theme.highlightedTextColor
            }
        }
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: grid
        width: grid.width - Kirigami.Units.gridUnit * 4
        visible: grid.count === 0 && !page.album.loading
        text: page.album.errorMessage.length > 0 ? page.album.errorMessage
                                                  : KI18n.i18nc("@info", "This album is empty.")
    }

    // On top, but only listening: the grid would keep a click beside the tiles from the page.
    Item {
        anchors.fill: parent

        PointHandler {
            acceptedButtons: Qt.AllButtons
            onActiveChanged: page.highlightMediaId = -1
        }
    }

    MediaTileMenu {
        id: tileMenu

        objectName: "tileMenu"
        library: page.album
        connection: page.connection
        mediaActions: page.mediaActions
        inAlbum: true
        onOpenRequested: row => page.mediaOpenRequested(row)
        onCopyRequested: row => page.mediaCopyRequested(row)
        onDownloadRequested: row => page.mediaDownloadRequested(row)
        onFolderRequested: row => page.mediaFolderRequested(row)
        onRemoveFromAlbumRequested: row => page.askToRemove(row)
        onDeleteRequested: row => page.mediaDeleteRequested(row)
    }
}
