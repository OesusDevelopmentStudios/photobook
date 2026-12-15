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

    signal albumOpenRequested(int row)
    signal albumOverviewRequested(string name)

    function focusFilter() {
        libraryView.sidebarVisible = true;
        sidebar.focusFilter();
    }

    function resizeTiles(resize) {
        grid.resizeTiles(resize);
    }

    spacing: 0

    AlbumsSidebar {
        id: sidebar

        Layout.fillHeight: true
        Layout.preferredWidth: Kirigami.Units.gridUnit * 14
        visible: view.libraryView.sidebarVisible
        albums: view.albums
        libraryView: view.libraryView
        onTileSizeRequested: gridUnits => view.resizeTiles(() => view.libraryView.tileSize = gridUnits)
    }

    Kirigami.Separator {
        Layout.fillHeight: true
        visible: sidebar.visible
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Kirigami.Theme.colorSet: Kirigami.Theme.View
        Kirigami.Theme.inherit: false
        color: Kirigami.Theme.backgroundColor

        TileGrid {
            id: grid

            objectName: "albumGrid"
            libraryView: view.libraryView
            anchors.fill: parent
            model: view.albums
            cellHeight: cellWidth + Kirigami.Units.gridUnit * 2.5  // the name and count below

            delegate: AlbumTile {
                width: grid.cellWidth
                height: grid.cellHeight
                thumbnailSize: grid.thumbnailSize
                useLargeThumbnail: grid.largeThumbnails
                onOpenRequested: row => view.albumOpenRequested(row)
                onOverviewRequested: name => view.albumOverviewRequested(name)
                onMenuRequested: (row, name) => {
                    albumMenu.row = row;
                    albumMenu.name = name;
                    albumMenu.popup();
                }
            }
        }

        // Open as a click does; the overview as Alt+click does.
        Components.ConvergentContextMenu {
            id: albumMenu

            objectName: "albumMenu"

            property int row: -1
            property string name

            Kirigami.Action {
                icon.name: "document-open"
                text: KI18n.i18nc("@action:inmenu", "Open")
                onTriggered: view.albumOpenRequested(albumMenu.row)
            }

            Kirigami.Action {
                icon.name: "view-list-icons"
                text: KI18n.i18nc("@action:inmenu", "Album Overview")
                onTriggered: view.albumOverviewRequested(albumMenu.name)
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
            running: view.albums.loading && view.albums.totalCount === 0
            visible: running
        }

        Kirigami.PlaceholderMessage {
            objectName: "noAlbums"
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            visible: view.albums.count === 0 && !view.albums.loading && view.albums.errorMessage.length === 0
            icon.name: "folder-pictures"
            text: view.albums.totalCount > 0 ? KI18n.i18nc("@info:placeholder", "No album matches")
                                             : KI18n.i18nc("@info:placeholder", "No albums yet")
            explanation: view.albums.totalCount > 0 ? view.albums.filterText : ""
        }
    }
}
