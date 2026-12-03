// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// The Settings page's categories, in the window's colours as the library's sidebar.
Rectangle {
    id: sidebar

    // Each {key, name, icon}
    required property list<var> categories
    property string currentKey
    property bool showsCurrent: true  // in a narrow window the list alone is shown: nothing is current

    signal chosen(string key)

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    ListView {
        id: list

        objectName: "settingsCategories"
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        model: sidebar.categories
        clip: true

        delegate: Controls.ItemDelegate {
            required property var modelData

            objectName: "category_" + modelData.key
            width: ListView.view.width
            icon.name: modelData.icon
            text: modelData.name
            highlighted: sidebar.showsCurrent && modelData.key === sidebar.currentKey
            onClicked: sidebar.chosen(modelData.key)
        }
    }
}
