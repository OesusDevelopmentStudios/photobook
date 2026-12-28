// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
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
    readonly property bool sortedByDate: albums.sort === Albums.Sort.NewestFirst
                                         || albums.sort === Albums.Sort.OldestFirst

    signal groupingRequested(int grouping)  // the view does it, and keeps its place if it can
    signal stopSelectingRequested()  // the window asks first about unapplied changes

    function focusSearch() {
        searchField.forceActiveFocus();
        searchField.selectAll();
    }

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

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

            ChoiceList {
                Layout.fillWidth: true
                title: KI18n.i18nc("@title:group", "Sort")
                choices: [
                    {value: Albums.Sort.RecentlyChanged, name: "sortByChange",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Recently changed")},
                    {value: Albums.Sort.NewestFirst, name: "sortByNewest",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Newest first")},
                    {value: Albums.Sort.OldestFirst, name: "sortByOldest",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Oldest first")},
                    {value: Albums.Sort.LargestFirst, name: "sortByLargest",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Largest first")},
                    {value: Albums.Sort.SmallestFirst, name: "sortBySmallest",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Smallest first")},
                    {value: Albums.Sort.Name, name: "sortByName",
                     text: KI18n.i18nc("@option:radio Sort order of albums", "Name")},
                ]
                current: sidebar.albums.sort
                onChosen: sort => sidebar.albums.sort = sort
            }

            // Years only for a sort by date; the choice shown is the grouping shown.
            ChoiceList {
                Layout.fillWidth: true
                title: KI18n.i18nc("@title:group", "Group")
                choices: [
                    {value: Albums.Grouping.None, name: "groupNone",
                     text: KI18n.i18nc("@option:radio No groups", "None")},
                    {value: Albums.Grouping.Year, name: "groupByYear",
                     text: KI18n.i18nc("@option:radio Group by", "Year")},
                    {value: Albums.Grouping.Category, name: "groupByCategory",
                     text: KI18n.i18nc("@option:radio Group albums by", "Category")},
                ]
                hiddenValues: sidebar.sortedByDate ? [] : [Albums.Grouping.Year]
                current: sidebar.albums.shownGrouping
                onChosen: grouping => sidebar.groupingRequested(grouping)
            }

            TileSizeSlider {
                Layout.fillWidth: true
                libraryView: sidebar.libraryView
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

        EditTagsButton {
            objectName: "selectAlbums"
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            items: sidebar.albums
            onStopRequested: sidebar.stopSelectingRequested()
        }
    }
}
