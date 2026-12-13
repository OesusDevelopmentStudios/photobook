// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.ki18n

// Centred on centreOf (the page), not just in the room the header leaves, as long as they fit; when they do not, the
// current tab's name with a drop-down of all tabs. A right-click on a tab offers what can be done with it.
Item {
    id: bar

    required property LibraryView libraryView
    property Item centreOf: parent

    readonly property LibraryTabList tabList: libraryView.tabs
    readonly property bool collapsed: tabs.implicitWidth > width

    function showMenu(row: int) {
        tabMenu.row = row;
        tabMenu.removable = tabList.isRemovable(row);
        tabMenu.popup();
    }

    component HeaderTab: Controls.AbstractButton {
        id: tab

        property bool current: false
        property int row: -1

        height: bar.height
        leftPadding: Kirigami.Units.gridUnit
        rightPadding: Kirigami.Units.gridUnit
        Accessible.role: Accessible.PageTab
        Accessible.selected: current

        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: bar.showMenu(tab.row)
        }

        contentItem: Controls.Label {
            text: tab.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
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
            bar.width;  // a dependency: mapToItem() alone is not one
            const origin = bar.mapToItem(bar.centreOf, 0, 0).x;
            return (bar.centreOf.width - width) / 2 - origin;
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

                objectName: "tab_" + index
                text: name
                row: index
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

        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: bar.showMenu(bar.tabList.current)
        }
    }

    // The Albums tab and the last media tab cannot go: greyed out there.
    Components.ConvergentContextMenu {
        id: tabMenu

        objectName: "tabMenu"

        property int row: -1
        property bool removable: false

        Kirigami.Action {
            icon.name: "tab-close"
            text: KI18n.i18nc("@action:inmenu", "Remove Tab")
            enabled: tabMenu.removable
            onTriggered: bar.tabList.remove(tabMenu.row)
        }
    }
}
