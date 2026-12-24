// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

Rectangle {
    id: sidebar

    required property Albums albums
    required property LibraryView libraryView
    required property BulkAlbumEditor bulkAlbumEditor
    required property SearchSuggestions searchSuggestions

    readonly property bool selecting: albums.selecting

    // A request: the view resizes the tiles and keeps its place in the grid.
    signal tileSizeRequested(int gridUnits)
    signal groupingRequested(int grouping)  // likewise: the view knows whether it keeps its place
    signal stopSelectingRequested()  // the window asks first about unapplied changes

    function focusSearch() {
        searchField.forceActiveFocus();
        searchField.selectAll();
    }

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    Controls.ButtonGroup {
        id: sortGroup
    }

    Controls.ButtonGroup {
        id: groupingGroup
    }

    // Each tab its own search
    Connections {
        target: sidebar.libraryView.tabs

        function onCurrentChanged() {
            searchField.showSearchedText();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.smallSpacing

        // As the media's: the albums' own tags; a plain word also finds part of a name or tag.
        LibrarySearchField {
            id: searchField

            objectName: "albumSearch"
            Layout.fillWidth: true
            searchSuggestions: sidebar.searchSuggestions
            searchedText: sidebar.albums.searchText
            offersHelp: false  // its examples are the media's
            onSearchRequested: text => sidebar.albums.search(text)
        }

        ColumnLayout {
            Layout.fillWidth: true
            visible: !sidebar.selecting
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Heading {
                Layout.topMargin: Kirigami.Units.largeSpacing
                level: 4
                text: KI18n.i18nc("@title:group", "Sort")
            }

            Repeater {
                model: [
                    {sort: Albums.Sort.RecentlyChanged, name: "sortByChange",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Recently changed")},
                    {sort: Albums.Sort.NewestFirst, name: "sortByNewest",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Newest first")},
                    {sort: Albums.Sort.OldestFirst, name: "sortByOldest",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Oldest first")},
                    {sort: Albums.Sort.LargestFirst, name: "sortByLargest",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Largest first")},
                    {sort: Albums.Sort.SmallestFirst, name: "sortBySmallest",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Smallest first")},
                    {sort: Albums.Sort.Name, name: "sortByName",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Name")},
                ]

                delegate: Controls.RadioButton {
                    id: sortButton

                    required property var modelData

                    objectName: modelData.name
                    text: modelData.text
                    checked: sidebar.albums.sort === modelData.sort
                    Controls.ButtonGroup.group: sortGroup
                    onToggled: sidebar.albums.sort = sortButton.modelData.sort
                }
            }

            Kirigami.Heading {
                Layout.topMargin: Kirigami.Units.largeSpacing
                level: 4
                text: KI18n.i18nc("@title:group", "Group")
            }

            // Years only for a sort by date; the choice shown is the grouping shown.
            Repeater {
                model: [
                    {grouping: Albums.Grouping.None, name: "groupNone", byDate: false,
                     text: KI18n.i18nc("@option:radio No groups", "None")},
                    {grouping: Albums.Grouping.Year, name: "groupByYear", byDate: true,
                     text: KI18n.i18nc("@option:radio Group by", "Year")},
                    {grouping: Albums.Grouping.Category, name: "groupByCategory", byDate: false,
                     text: KI18n.i18nc("@option:radio Group albums by", "Category")},
                ]

                delegate: Controls.RadioButton {
                    required property var modelData

                    objectName: modelData.name
                    text: modelData.text
                    visible: !modelData.byDate || sidebar.albums.sort === Albums.Sort.NewestFirst
                             || sidebar.albums.sort === Albums.Sort.OldestFirst
                    checked: sidebar.albums.shownGrouping === modelData.grouping
                    Controls.ButtonGroup.group: groupingGroup
                    onToggled: sidebar.groupingRequested(modelData.grouping)
                }
            }

            TileSizeSlider {
                Layout.fillWidth: true
                libraryView: sidebar.libraryView
                onSizeRequested: gridUnits => sidebar.tileSizeRequested(gridUnits)
            }
        }

        BulkTagPanel {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            visible: sidebar.selecting
            editor: sidebar.bulkAlbumEditor
            onClearSelectionRequested: sidebar.albums.clearSelection()
        }

        Item {
            Layout.fillHeight: true
            visible: !sidebar.selecting
        }

        Controls.Button {
            objectName: "selectAlbums"
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            icon.name: sidebar.selecting ? "dialog-ok" : "tag-edit"
            text: sidebar.selecting ? KI18n.i18nc("@action:button Stop selecting items for their tags", "Done")
                                    : KI18n.i18nc("@action:button", "Edit Tags")
            onClicked: sidebar.selecting ? sidebar.stopSelectingRequested() : sidebar.albums.startSelecting()
        }
    }
}
