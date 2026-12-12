// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// The Settings page's categories, in the window's colours as the library's sidebar, with a search: while text is
// typed, the list holds the categories with matching settings, each followed by those settings. A setting matches
// when every word typed is found in its name, one of its keywords, or its category's name. Below the categories,
// set apart: pages of their own (About), which the search finds the same way.
Rectangle {
    id: sidebar

    // Each {key, name, icon}
    required property list<var> categories
    // Each {category, name, keywords}; the page leaves out those not shown
    required property list<var> settings
    // Each {key, name, icon, keywords}
    property list<var> pages: []
    readonly property list<var> pagesShown: searching ? pages.filter(entry => matches(entry, "")) : pages
    property string currentKey
    readonly property string searchText: searchBar.text.trim().toLowerCase()
    readonly property bool searching: searchText.length > 0
    readonly property list<var> rows: searching ? matchingRows() : categories.map(category => ({category: category}))

    signal chosen(string key)
    signal settingChosen(var setting)
    signal pageRequested(string key)

    function focusSearch() {
        searchBar.forceActiveFocus();
        searchBar.selectAll();
    }

    function matches(setting: var, categoryName: string): bool {
        const words = [setting.name, categoryName, ...setting.keywords].map(word => word.toLowerCase());
        return searchText.split(/\s+/).every(typed => words.some(word => word.includes(typed)));
    }

    // A category row, then one row for each of its matching settings
    function matchingRows(): list<var> {
        const found = [];
        for (const category of categories) {
            const settingsFound = settings.filter(setting => setting.category === category.key
                                                  && matches(setting, category.name));
            if (settingsFound.length > 0) {
                found.push({category: category});
                for (const setting of settingsFound) {
                    found.push({category: category, setting: setting});
                }
            }
        }
        return found;
    }

    function chooseFirstMatch() {
        const first = rows.find(row => row.setting !== undefined);
        if (first) {
            settingChosen(first.setting);
        } else if (pagesShown.length > 0) {
            pageRequested(pagesShown[0].key);
        }
    }

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing

        SearchBar {
            id: searchBar

            objectName: "settingsSearch"
            Layout.fillWidth: true
            placeholderText: KI18n.i18nc("@info:placeholder", "Search settings…")
            onAccepted: sidebar.chooseFirstMatch()
        }

        ListView {
            id: list

            objectName: "settingsCategories"
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: sidebar.rows
            clip: true

            delegate: Controls.ItemDelegate {
                id: row

                required property var modelData
                readonly property bool isSetting: modelData.setting !== undefined

                objectName: row.isSetting ? "setting_" + row.modelData.setting.name
                                          : "category_" + row.modelData.category.key
                width: ListView.view.width
                leftPadding: row.isSetting ? Kirigami.Units.gridUnit * 2 : Kirigami.Units.largeSpacing
                icon.name: row.isSetting ? "" : row.modelData.category.icon
                text: row.isSetting ? row.modelData.setting.name : row.modelData.category.name
                font.bold: !row.isSetting && sidebar.searching
                highlighted: !sidebar.searching && row.modelData.category.key === sidebar.currentKey
                onClicked: row.isSetting ? sidebar.settingChosen(row.modelData.setting)
                                         : sidebar.chosen(row.modelData.category.key)
            }

            footer: ColumnLayout {
                width: ListView.view.width
                spacing: 0

                Kirigami.Separator {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    Layout.bottomMargin: Kirigami.Units.smallSpacing
                    visible: sidebar.pagesShown.length > 0 && list.count > 0
                }

                Repeater {
                    model: sidebar.pagesShown

                    delegate: Controls.ItemDelegate {
                        id: pageRow

                        required property var modelData

                        objectName: "page_" + pageRow.modelData.key
                        Layout.fillWidth: true
                        leftPadding: Kirigami.Units.largeSpacing
                        icon.name: pageRow.modelData.icon
                        text: pageRow.modelData.name
                        onClicked: sidebar.pageRequested(pageRow.modelData.key)
                    }
                }
            }
        }

        Kirigami.PlaceholderMessage {
            objectName: "noSettingMatches"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: sidebar.searching && sidebar.rows.length === 0 && sidebar.pagesShown.length === 0
            text: KI18n.i18nc("@info:placeholder", "No setting matches")
        }
    }
}
