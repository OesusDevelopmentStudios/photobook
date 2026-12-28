// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// Centred on centreOf (the page), not just in the room the header leaves, as long as they fit; when they do not, the
// current tab's name with a drop-down of all tabs. The tabs are set up in the settings.
Item {
    id: bar

    required property LibraryView libraryView
    property Item centreOf: parent

    readonly property LibraryTabList tabList: libraryView.tabs
    readonly property bool collapsed: tabs.implicitWidth > width

    component HeaderTab: Controls.AbstractButton {
        id: tab

        property bool current: false

        height: bar.height
        leftPadding: Kirigami.Units.gridUnit
        rightPadding: Kirigami.Units.gridUnit
        Accessible.role: Accessible.PageTab
        Accessible.selected: current

        contentItem: Row {
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Icon {
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: Kirigami.Units.iconSizes.small
                implicitHeight: Kirigami.Units.iconSizes.small
                source: tab.icon.name
            }

            Controls.Label {
                anchors.verticalCenter: parent.verticalCenter
                text: tab.text
                textFormat: Text.PlainText
            }
        }

        background: Rectangle {
            color: tab.current || tab.hovered ? Qt.alpha(Kirigami.Theme.highlightColor, 0.22) : "transparent"
            border.width: tab.visualFocus ? 1 : 0
            border.color: Kirigami.Theme.highlightColor

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 3
                visible: tab.current
                color: Kirigami.Theme.highlightColor
            }
        }
    }

    implicitWidth: tabs.implicitWidth
    implicitHeight: tabs.implicitHeight

    Row {
        id: tabs

        readonly property real centredX: {
            // Measured from the bar's middle, so it follows the bar's width: mapToItem() alone is no dependency.
            const middle = bar.mapToItem(bar.centreOf, bar.width / 2, 0).x;
            return (bar.width - width + bar.centreOf.width) / 2 - middle;
        }

        x: Math.max(0, Math.min(bar.width - width, centredX))
        height: bar.height
        // Hidden, not invisible: its width is what the tabs need, whether they fit or not.
        opacity: bar.collapsed ? 0 : 1
        enabled: !bar.collapsed
        Accessible.ignored: bar.collapsed

        Repeater {
            model: bar.libraryView.tabs

            HeaderTab {
                required property int index
                required property string name
                required property string iconName

                objectName: "tab_" + index
                text: name
                icon.name: iconName
                current: index === bar.tabList.current
                onClicked: bar.tabList.current = index
            }
        }
    }

    Controls.ComboBox {
        id: dropDown

        objectName: "tabDropDown"
        anchors.centerIn: parent
        width: Math.min(implicitWidth, bar.width)
        visible: bar.collapsed
        flat: true
        model: bar.tabList
        textRole: "name"
        currentIndex: bar.tabList.current
        onActivated: index => bar.tabList.current = index
    }
}
