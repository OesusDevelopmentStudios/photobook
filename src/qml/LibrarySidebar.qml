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

    required property Library library
    required property LibraryView libraryView
    required property BulkTagEditor bulkTagEditor
    required property SearchSuggestions searchSuggestions

    readonly property bool selecting: library.selecting

    signal groupingRequested(int grouping)  // the page does it, and the grid keeps its place
    signal stopSelectingRequested()  // the window asks first about unapplied tag changes
    signal searchHelpRequested()
    signal newAlbumRequested(string typedName)  // from the album field of the tag changes, for bulkTagEditor

    function focusSearch() {
        searchField.forceActiveFocus();
        searchField.selectAll();
    }

    // The window's colours, so the sidebar stands apart from the grid, as Dolphin's panels do.
    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    Controls.Action {
        id: shuffleAgain

        icon.name: "media-playlist-shuffle"
        text: KI18n.i18nc("@action:button", "Shuffle Again")
        onTriggered: sidebar.library.order = Library.Order.Random  // chosen again: shuffled again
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

        LibrarySearchField {
            id: searchField

            objectName: "mediaSearch"
            Layout.fillWidth: true
            searchSuggestions: sidebar.searchSuggestions
            searchedText: sidebar.library.searchText
            onSearchRequested: text => sidebar.library.search(text)
            onHelpRequested: sidebar.searchHelpRequested()
        }

        ColumnLayout {
            Layout.fillWidth: true
            visible: !sidebar.selecting
            spacing: Kirigami.Units.smallSpacing

            ChoiceList {
                Layout.fillWidth: true
                title: KI18n.i18nc("@title:group", "Sort")
                choices: [
                    {value: Library.Order.NewestFirst, name: "sortByNewest",
                     text: KI18n.i18nc("@option:radio Sort order", "Newest first")},
                    {value: Library.Order.OldestFirst, name: "sortByOldest",
                     text: KI18n.i18nc("@option:radio Sort order", "Oldest first")},
                    {value: Library.Order.RecentlyAdded, name: "sortByAdded",
                     text: KI18n.i18nc("@option:radio Sort order", "Recently added")},
                    {value: Library.Order.Random, name: "sortRandomly", action: shuffleAgain,
                     text: KI18n.i18nc("@option:radio Sort order", "Random")},
                ]
                current: sidebar.library.order
                onChosen: order => sidebar.library.order = order
            }

            // A random order has no dates to group by.
            ChoiceList {
                Layout.fillWidth: true
                visible: sidebar.library.order !== Library.Order.Random
                title: KI18n.i18nc("@title:group", "Group")
                choices: [
                    {value: Library.Grouping.None, name: "groupNone",
                     text: KI18n.i18nc("@option:radio No groups", "None")},
                    {value: Library.Grouping.Year, name: "groupByYear",
                     text: KI18n.i18nc("@option:radio Group by", "Year")},
                    {value: Library.Grouping.Month, name: "groupByMonth",
                     text: KI18n.i18nc("@option:radio Group by", "Month")},
                ]
                current: sidebar.library.grouping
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
            editor: sidebar.bulkTagEditor
            onClearSelectionRequested: sidebar.library.clearSelection()
            onNewAlbumRequested: typedName => sidebar.newAlbumRequested(typedName)
        }

        Item {
            Layout.fillHeight: true
            visible: !sidebar.selecting
        }

        EditTagsButton {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            items: sidebar.library
            onStopRequested: sidebar.stopSelectingRequested()
        }
    }
}
