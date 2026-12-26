// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

Kirigami.Page {
    id: page

    required property Library library
    required property Albums albums
    required property LibraryView libraryView
    required property SidebarWidth sidebarWidth
    required property BulkTagEditor bulkTagEditor
    required property BulkAlbumEditor bulkAlbumEditor
    required property SearchSuggestions searchSuggestions
    required property SearchSuggestions albumSearchSuggestions
    required property Navigator navigator
    required property Connection connection
    required property MediaActions mediaActions
    required property UpdateCheck updateCheck
    required property ServerUpdateNotice serverUpdateNotice

    signal openFileRequested()
    signal openFolderRequested()
    signal serverPageRequested()
    signal uploadRequested()
    signal mediaOpenRequested(int row)
    signal mediaCopyRequested(int row)
    signal mediaDownloadRequested(int row)  // with a selection, its videos
    signal mediaDeleteRequested(int row)  // with a selection, all of it; the window asks first
    signal mediaFolderRequested(int row)
    signal albumOverviewRequested(string tag)
    signal albumViewerRequested(int row)
    signal stopSelectingRequested()  // the window asks first about unapplied changes
    signal newAlbumRequested(string typedName)  // from the album field of the tag changes, for bulkTagEditor

    readonly property int connectionState: connection.state
    readonly property bool loggedIn: connectionState === Connection.State.LoggedIn
    readonly property bool albumsTab: libraryView.tabs.currentKind === LibraryTabList.Kind.Albums
    readonly property bool selecting: albumsTab ? albums.selecting : library.selecting
    title: libraryView.tabs.currentName
    padding: 0
    // Above both tabs, also while not logged in
    header: ColumnLayout {
        spacing: 0

        UpdateBanner {
            Layout.fillWidth: true
            updateCheck: page.updateCheck
        }

        ServerUpdateBanner {
            Layout.fillWidth: true
            notice: page.serverUpdateNotice
        }
    }

    // The viewer may have stepped far on, and tags given there may have changed the albums.
    onIsCurrentPageChanged: {
        if (!isCurrentPage) {
            return;
        }
        if (albumsTab) {
            albums.reload();
        } else if (navigator.browsingLibrary && navigator.currentIndex >= 0) {
            grid.positionViewAtTile(navigator.currentIndex, TableView.Contain);
        }
    }
    onAlbumsTabChanged: {
        if (albumsTab) {
            albums.reload();
        }
    }

    // The grid on show keeps its top tile in view.
    function resizeTiles(resize) {
        if (albumsTab) {
            albumsView.resizeTiles(resize);
            return;
        }

        grid.resizeTiles(resize);
    }

    // The sidebar's toggle sits at the left, next to the sidebar it shows.
    titleDelegate: RowLayout {
        spacing: Kirigami.Units.smallSpacing

        IconButton {
            action: sidebarAction
            visible: page.loggedIn
        }

        Kirigami.Heading {
            Layout.fillWidth: true
            visible: !page.loggedIn  // logged in, the tabs say where the page is
            text: page.title
            elide: Text.ElideRight
            maximumLineCount: 1
        }

        // The tab stays while items are being selected in it.
        LibraryTabs {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: page.loggedIn
            enabled: !page.selecting
            libraryView: page.libraryView
            centreOf: page
        }
    }

    // Only while the library is shown: the viewer may be on top of it.
    Kirigami.Action {
        id: sidebarAction

        icon.name: "sidebar-show-symbolic"
        text: KI18n.i18nc("@action:intoolbar", "Show Sidebar")
        shortcut: "F9"  // as Dolphin's panels
        checkable: true
        checked: page.libraryView.sidebarVisible
        enabled: page.loggedIn && page.isCurrentPage
        onToggled: page.libraryView.sidebarVisible = checked
    }

    Kirigami.Action {
        shortcut: "Escape"
        enabled: page.loggedIn && page.isCurrentPage && page.selecting
        onTriggered: page.stopSelectingRequested()
    }

    Kirigami.Action {
        shortcut: StandardKey.Find
        enabled: page.loggedIn && page.isCurrentPage
        onTriggered: {
            if (page.albumsTab) {
                albumsView.focusSearch();
                return;
            }
            page.libraryView.sidebarVisible = true;
            sidebar.focusSearch();
        }
    }

    Kirigami.Action {
        shortcut: "F1"
        enabled: page.loggedIn && page.isCurrentPage && !page.albumsTab
        onTriggered: searchHelp.open()
    }

    SearchHelpSheet {
        id: searchHelp
    }

    // The Delete key deletes the selection; without one there is no item to point at.
    Shortcut {
        sequences: [StandardKey.Delete]
        enabled: page.isCurrentPage && !page.albumsTab && page.connection.mayDeleteMedia
                 && page.library.selectedCount > 0 && !page.library.tooManySelected && !page.library.deleting
        onActivated: page.mediaDeleteRequested(-1)  // with a selection, the row does not matter
    }

    MediaTileMenu {
        id: tileMenu

        objectName: "tileMenu"
        library: page.library
        connection: page.connection
        mediaActions: page.mediaActions
        onOpenRequested: row => page.mediaOpenRequested(row)
        onCopyRequested: row => page.mediaCopyRequested(row)
        onDownloadRequested: row => page.mediaDownloadRequested(row)
        onFolderRequested: row => page.mediaFolderRequested(row)
        onDeleteRequested: row => page.mediaDeleteRequested(row)
    }

    actions: [
        Kirigami.Action {
            icon.name: "zoom-in"
            text: KI18n.i18nc("@action:inmenu", "Larger Tiles")
            shortcut: StandardKey.ZoomIn
            displayHint: Kirigami.DisplayHint.AlwaysHide
            visible: page.loggedIn
            enabled: page.isCurrentPage && page.libraryView.tileSize < page.libraryView.maximumTileSize
            onTriggered: page.resizeTiles(() => page.libraryView.resizeTilesBySteps(1))
        },
        Kirigami.Action {
            icon.name: "zoom-out"
            text: KI18n.i18nc("@action:inmenu", "Smaller Tiles")
            shortcut: StandardKey.ZoomOut
            displayHint: Kirigami.DisplayHint.AlwaysHide
            visible: page.loggedIn
            enabled: page.isCurrentPage && page.libraryView.tileSize > page.libraryView.minimumTileSize
            onTriggered: page.resizeTiles(() => page.libraryView.resizeTilesBySteps(-1))
        },
        Kirigami.Action {
            icon.name: "cloud-upload"
            text: KI18n.i18nc("@action:inmenu", "Upload…")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            visible: page.loggedIn
            onTriggered: page.uploadRequested()
        },
        Kirigami.Action {
            icon.name: "document-open"
            text: KI18n.i18nc("@action:inmenu", "Open File…")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onTriggered: page.openFileRequested()
        },
        Kirigami.Action {
            icon.name: "folder-open"
            text: KI18n.i18nc("@action:inmenu", "Open Folder…")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onTriggered: page.openFolderRequested()
        },
        Kirigami.Action {
            icon.name: page.loggedIn ? "configure" : "network-server"
            text: page.loggedIn ? KI18n.i18nc("@action:inmenu", "Settings…")
                                : KI18n.i18nc("@action:inmenu", "Connect to Server…")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onTriggered: page.serverPageRequested()
        }
    ]

    RowLayout {
        anchors.fill: parent
        spacing: 0
        visible: page.loggedIn && !page.albumsTab

        LibrarySidebar {
            id: sidebar

            Layout.fillHeight: true
            Layout.preferredWidth: sidebarEdge.shownWidth
            // Also while selecting media: the panel for their tags is there.
            visible: page.libraryView.sidebarVisible || page.library.selecting
            library: page.library
            libraryView: page.libraryView
            bulkTagEditor: page.bulkTagEditor
            searchSuggestions: page.searchSuggestions
            onTileSizeRequested: gridUnits => page.resizeTiles(() => page.libraryView.tileSize = gridUnits)
            onGroupingRequested: grouping => grid.keepTopTile(() => page.library.grouping = grouping)
            onStopSelectingRequested: page.stopSelectingRequested()
            onSearchHelpRequested: searchHelp.open()
            onNewAlbumRequested: typedName => page.newAlbumRequested(typedName)
        }

        SidebarEdge {
            id: sidebarEdge

            sidebarWidth: page.sidebarWidth
            availableWidth: page.width
            Layout.fillHeight: true
            visible: sidebar.visible
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Kirigami.Theme.colorSet: Kirigami.Theme.View
            Kirigami.Theme.inherit: false
            color: Kirigami.Theme.backgroundColor

            TileRowsView {
                id: grid

                objectName: "mediaGrid"
                libraryView: page.libraryView
                anchors.fill: parent
                sourceModel: page.loggedIn ? page.library : null
                loadingMore: page.library.loading

                function loadMoreIfNearTheEnd() {
                    if (contentY + height * 3 > contentHeight) {
                        page.library.loadMore();
                    }
                }

                onContentYChanged: loadMoreIfNearTheEnd()
                onRowsChanged: loadMoreIfNearTheEnd()  // a short page may not fill the window
                onHeightChanged: loadMoreIfNearTheEnd()

                tile: LibraryTile {
                    thumbnailSize: grid.thumbnailSize
                    useLargeThumbnail: grid.largeThumbnails
                    selecting: page.library.selecting
                    onOpenRequested: row => page.mediaOpenRequested(row)
                    onSelectionToggled: row => page.library.toggleSelected(row)
                    onRangeSelected: (row, addToSelection) => page.library.selectRange(row, addToSelection)
                    onMenuRequested: row => {
                        tileMenu.popupFor(row, isVideo);
                    }
                }
            }

            Kirigami.InlineMessage {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: Kirigami.Units.smallSpacing
                visible: page.library.errorMessage.length > 0
                type: Kirigami.MessageType.Error
                text: page.library.errorMessage
                actions: [
                    Kirigami.Action {
                        icon.name: "view-refresh"
                        text: KI18n.i18nc("@action:button", "Try Again")
                        onTriggered: page.library.reload()
                    }
                ]
            }

            Kirigami.PlaceholderMessage {
                anchors.centerIn: parent
                width: parent.width - Kirigami.Units.gridUnit * 4
                visible: page.library.count === 0 && !page.library.loading
                         && page.library.errorMessage.length === 0
                icon.name: "image-x-generic"
                text: page.library.searchText.length > 0
                      ? KI18n.i18nc("@info:placeholder", "Nothing matches")
                      : KI18n.i18nc("@info:placeholder", "No photos or videos in the library yet")
                explanation: page.library.searchText  // as typed: the tab's filter stays out of sight
            }
        }
    }

    AlbumsView {
        id: albumsView

        anchors.fill: parent
        visible: page.loggedIn && page.albumsTab
        albums: page.albums
        libraryView: page.libraryView
        sidebarWidth: page.sidebarWidth
        bulkAlbumEditor: page.bulkAlbumEditor
        searchSuggestions: page.albumSearchSuggestions
        onAlbumOverviewRequested: tag => page.albumOverviewRequested(tag)
        onAlbumViewerRequested: row => page.albumViewerRequested(row)
        onStopSelectingRequested: page.stopSelectingRequested()
    }

    Kirigami.LoadingPlaceholder {
        anchors.centerIn: parent
        visible: page.connectionState === Connection.State.RestoringLogin
        text: KI18n.i18nc("@info:placeholder", "Connecting to %1…", page.connection.serverAddress)
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: page.connectionState === Connection.State.Offline
                 || page.connectionState === Connection.State.ServerUnusable
        icon.name: page.connectionState === Connection.State.Offline ? "network-disconnect" : "dialog-warning"
        text: page.connectionState === Connection.State.Offline
              ? KI18n.i18nc("@info:placeholder %1 is a server address", "%1 does not answer",
                            page.connection.serverAddress)
              : KI18n.i18nc("@info:placeholder %1 is a server address", "%1 cannot be used",
                            page.connection.serverAddress)
        explanation: page.connection.errorMessage
        helpfulAction: Kirigami.Action {
            icon.name: "view-refresh"
            text: KI18n.i18nc("@action:button", "Try Again")
            onTriggered: page.connection.restoreLogin()
        }
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: !page.loggedIn && page.connectionState !== Connection.State.RestoringLogin
                 && page.connectionState !== Connection.State.Offline
                 && page.connectionState !== Connection.State.ServerUnusable
        icon.name: "network-server"
        text: KI18n.i18nc("@info:placeholder", "Not logged in")
        explanation: page.connection.errorMessage
        helpfulAction: Kirigami.Action {
            icon.name: "go-next"
            text: KI18n.i18nc("@action:button", "Log In…")
            onTriggered: page.serverPageRequested()
        }
    }
}
