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

    // A request: the page resizes the tiles and keeps its place in the grid.
    signal tileSizeRequested(int gridUnits)
    signal groupingRequested(int grouping)  // likewise: the grid keeps its place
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

    Controls.ButtonGroup {
        id: orderGroup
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

            Kirigami.Heading {
                Layout.topMargin: Kirigami.Units.largeSpacing
                level: 4
                text: KI18n.i18nc("@title:group", "Sort")
            }

            Controls.RadioButton {
                text: KI18n.i18nc("@option:radio Sort order", "Newest first")
                checked: sidebar.library.order === Library.Order.NewestFirst
                Controls.ButtonGroup.group: orderGroup
                onToggled: sidebar.library.order = Library.Order.NewestFirst
            }

            Controls.RadioButton {
                text: KI18n.i18nc("@option:radio Sort order", "Oldest first")
                checked: sidebar.library.order === Library.Order.OldestFirst
                Controls.ButtonGroup.group: orderGroup
                onToggled: sidebar.library.order = Library.Order.OldestFirst
            }

            Controls.RadioButton {
                text: KI18n.i18nc("@option:radio Sort order", "Recently added")
                checked: sidebar.library.order === Library.Order.RecentlyAdded
                Controls.ButtonGroup.group: orderGroup
                onToggled: sidebar.library.order = Library.Order.RecentlyAdded
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Controls.RadioButton {
                    id: randomOrder

                    Layout.fillWidth: true
                    text: KI18n.i18nc("@option:radio Sort order", "Random")
                    checked: sidebar.library.order === Library.Order.Random
                    Controls.ButtonGroup.group: orderGroup
                    onToggled: sidebar.library.order = Library.Order.Random
                }

                // No taller than the radio button, so this row is spaced like the others
                IconButton {
                    objectName: "shuffleAgain"
                    Layout.preferredHeight: randomOrder.implicitHeight
                    Layout.preferredWidth: randomOrder.implicitHeight
                    padding: 0
                    icon.width: Kirigami.Units.iconSizes.small
                    icon.height: Kirigami.Units.iconSizes.small
                    icon.name: "media-playlist-shuffle"
                    text: KI18n.i18nc("@action:button", "Shuffle Again")
                    visible: sidebar.library.order === Library.Order.Random
                    onClicked: sidebar.library.order = Library.Order.Random  // chosen again: shuffled again
                }
            }

            // A random order has no dates to group by.
            ColumnLayout {
                Layout.fillWidth: true
                visible: sidebar.library.order !== Library.Order.Random
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Heading {
                    Layout.topMargin: Kirigami.Units.largeSpacing
                    level: 4
                    text: KI18n.i18nc("@title:group", "Group")
                }

                Repeater {
                    model: [
                        {grouping: Library.Grouping.None, name: "groupNone",
                         text: KI18n.i18nc("@option:radio No groups", "None")},
                        {grouping: Library.Grouping.Year, name: "groupByYear",
                         text: KI18n.i18nc("@option:radio Group by", "Year")},
                        {grouping: Library.Grouping.Month, name: "groupByMonth",
                         text: KI18n.i18nc("@option:radio Group by", "Month")},
                    ]

                    Controls.RadioButton {
                        required property var modelData

                        objectName: modelData.name
                        text: modelData.text
                        checked: sidebar.library.grouping === modelData.grouping
                        Controls.ButtonGroup.group: groupingGroup
                        onToggled: sidebar.groupingRequested(modelData.grouping)
                    }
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
            editor: sidebar.bulkTagEditor
            onClearSelectionRequested: sidebar.library.clearSelection()
            onNewAlbumRequested: typedName => sidebar.newAlbumRequested(typedName)
        }

        Item {
            Layout.fillHeight: true
            visible: !sidebar.selecting
        }

        Controls.Button {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            icon.name: sidebar.selecting ? "dialog-ok" : "tag-edit"
            text: sidebar.selecting ? KI18n.i18nc("@action:button Stop selecting items for their tags", "Done")
                                    : KI18n.i18nc("@action:button", "Edit Tags")
            onClicked: sidebar.selecting ? sidebar.stopSelectingRequested() : sidebar.library.startSelecting()
        }
    }
}
