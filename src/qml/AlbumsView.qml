// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.ki18n

RowLayout {
    id: view

    required property Albums albums
    required property LibraryView libraryView
    required property SidebarWidth sidebarWidth
    required property BulkAlbumEditor bulkAlbumEditor
    required property SearchSuggestions searchSuggestions

    signal albumOverviewRequested(string tag)
    signal albumViewerRequested(int row)  // its first item in the viewer, stepping through the album
    signal stopSelectingRequested()  // the window asks first about unapplied changes

    function focusSearch() {
        libraryView.sidebarVisible = true;
        sidebar.focusSearch();
    }

    function resizeTiles(resize) {
        grid.resizeTiles(resize);
    }

    // To or from categories, the albums come in another order, shown from the top; otherwise the top tile stays.
    function changeGrouping(grouping: int) {
        const reorders = grouping === Albums.Grouping.Category || albums.shownGrouping === Albums.Grouping.Category;
        if (reorders) {
            albums.grouping = grouping;
            grid.showFromTheTop();
        } else {
            grid.keepTopTile(() => albums.grouping = grouping);
        }
    }

    spacing: 0

    AlbumsSidebar {
        id: sidebar

        Layout.fillHeight: true
        Layout.preferredWidth: sidebarEdge.shownWidth
        // Also while selecting albums: the panel for their changes is there.
        visible: view.libraryView.sidebarVisible || view.albums.selecting
        albums: view.albums
        bulkAlbumEditor: view.bulkAlbumEditor
        libraryView: view.libraryView
        searchSuggestions: view.searchSuggestions
        onTileSizeRequested: gridUnits => view.resizeTiles(() => view.libraryView.tileSize = gridUnits)
        onGroupingRequested: grouping => view.changeGrouping(grouping)
        onStopSelectingRequested: view.stopSelectingRequested()
    }

    SidebarEdge {
        id: sidebarEdge

        sidebarWidth: view.sidebarWidth
        availableWidth: view.width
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

            objectName: "albumGrid"
            libraryView: view.libraryView
            anchors.fill: parent
            sourceModel: view.albums
            tileExtraHeight: Kirigami.Units.gridUnit * 2.5  // the name and count below

            tile: AlbumTile {
                thumbnailSize: grid.thumbnailSize
                useLargeThumbnail: grid.largeThumbnails
                selecting: view.albums.selecting
                onOpenRequested: tag => view.albumOverviewRequested(tag)
                onViewerRequested: row => view.albumViewerRequested(row)
                onSelectionToggled: row => view.albums.toggleSelected(row)
                onRangeSelected: (row, addToSelection) => view.albums.selectRange(row, addToSelection)
                onMenuRequested: (row, tag) => {
                    albumMenu.row = row;
                    albumMenu.tag = tag;
                    albumMenu.popup();
                }
            }
        }

        Components.ConvergentContextMenu {
            id: albumMenu

            objectName: "albumMenu"

            property int row: -1
            property string tag

            Kirigami.Action {
                icon.name: "document-open"
                text: KI18n.i18nc("@action:inmenu", "Open")
                onTriggered: view.albumOverviewRequested(albumMenu.tag)
            }

            Kirigami.Action {
                icon.name: "view-preview"
                text: KI18n.i18nc("@action:inmenu", "Open in Viewer")
                onTriggered: view.albumViewerRequested(albumMenu.row)
            }
        }

        Kirigami.InlineMessage {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: Kirigami.Units.smallSpacing
            visible: view.albums.errorMessage.length > 0
            type: Kirigami.MessageType.Error
            text: view.albums.errorMessage
            actions: [
                Kirigami.Action {
                    icon.name: "view-refresh"
                    text: KI18n.i18nc("@action:button", "Try Again")
                    onTriggered: view.albums.reload()
                }
            ]
        }

        Controls.BusyIndicator {
            anchors.centerIn: parent
            running: view.albums.loading && view.albums.count === 0
            visible: running
        }

        Kirigami.PlaceholderMessage {
            objectName: "noAlbums"
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            visible: view.albums.count === 0 && !view.albums.loading && view.albums.errorMessage.length === 0
            icon.name: "folder-pictures"
            text: view.albums.searchText.length > 0 ? KI18n.i18nc("@info:placeholder", "No album matches")
                                                    : KI18n.i18nc("@info:placeholder", "No albums yet")
            explanation: view.albums.searchText
        }
    }
}
