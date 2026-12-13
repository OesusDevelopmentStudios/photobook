// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// The library page's tabs, in their order: dragging one moves it, its × removes it after asking (Delete does too for
// the selected one), and + adds a media tab. A click selects a tab, to be edited below. The Albums tab and the last
// media tab stay. Every change is saved at once, on this computer.
ColumnLayout {
    id: settings

    required property LibraryTabList tabs

    property int selectedRow: 0

    function select(row: int) {
        selectedRow = Math.max(0, Math.min(row, tabs.count - 1));
    }

    function addTab() {
        const row = tabs.addMediaTab(KI18n.i18nc("@title:tab The name a new tab starts with", "New Tab"), "");
        if (row >= 0) {
            select(row);
        }
    }

    function askToRemove(row: int) {
        if (tabs.isRemovable(row)) {
            removeDialog.row = row;
            removeDialog.name = tabs.tabAt(row).name;
            removeDialog.open();
        }
    }

    // Dropped on another tab: it goes to that tab's place; anywhere else it goes back. Moved by `shift` from its place
    // in the row, which is its parent.
    function drop(element: Item, from: int, shift: point) {
        const centre = Qt.point(element.x + element.width / 2 + shift.x, element.y + element.height / 2 + shift.y);
        for (let row = 0; row < repeater.count; ++row) {
            const other = repeater.itemAt(row);
            if (row !== from && centre.x >= other.x && centre.x < other.x + other.width && centre.y >= other.y
                    && centre.y < other.y + other.height) {
                tabs.move(from, row);
                if (selectedRow === from) {
                    selectedRow = row;
                } else if (from < selectedRow && selectedRow <= row) {
                    --selectedRow;
                } else if (row <= selectedRow && selectedRow < from) {
                    ++selectedRow;
                }
                break;
            }
        }
    }

    spacing: Kirigami.Units.largeSpacing

    FocusScope {
        objectName: "tabElements"
        Layout.fillWidth: true
        implicitHeight: elements.implicitHeight
        activeFocusOnTab: true

        Keys.onDeletePressed: settings.askToRemove(settings.selectedRow)

        Flow {
            id: elements

            width: parent.width
            spacing: Kirigami.Units.smallSpacing

            Repeater {
                id: repeater

                model: settings.tabs

                delegate: Controls.Frame {
                    id: element

                    required property int index
                    required property string name

                    readonly property bool selected: index === settings.selectedRow
                    property point shift  // while dragged: how far from its place, as the row keeps its place

                    objectName: "tabElement_" + index
                    z: dragHandler.active ? 1 : 0
                    transform: Translate {
                        x: element.shift.x
                        y: element.shift.y
                    }
                    padding: Kirigami.Units.smallSpacing
                    leftPadding: Kirigami.Units.largeSpacing
                    Accessible.role: Accessible.ListItem
                    Accessible.name: name
                    Accessible.selected: selected

                    background: Rectangle {
                        radius: Kirigami.Units.cornerRadius
                        color: element.selected ? Qt.alpha(Kirigami.Theme.highlightColor, 0.25)
                                                : Kirigami.Theme.alternateBackgroundColor
                        border.width: element.selected || dragHandler.active ? 2 : 1
                        border.color: element.selected ? Kirigami.Theme.highlightColor
                                                       : Qt.alpha(Kirigami.Theme.textColor, 0.25)
                    }

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Controls.Label {
                            Layout.preferredHeight: removeButton.implicitHeight  // as tall with or without ×
                            verticalAlignment: Text.AlignVCenter
                            text: element.name
                        }

                        // Only where a tab may go: not the Albums tab, nor the last media tab
                        Controls.ToolButton {
                            id: removeButton

                            objectName: "removeTab_" + element.index
                            visible: settings.tabs.count > 0 && settings.tabs.isRemovable(element.index)
                            icon.name: "window-close"
                            icon.width: Kirigami.Units.iconSizes.small
                            icon.height: Kirigami.Units.iconSizes.small
                            display: Controls.AbstractButton.IconOnly
                            text: KI18n.i18nc("@action:button %1 is a tab's name", "Remove %1", element.name)
                            onClicked: settings.askToRemove(element.index)

                            Controls.ToolTip.text: text
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                        }
                    }

                    TapHandler {
                        onTapped: {
                            settings.select(element.index);
                            elements.parent.forceActiveFocus();
                        }
                    }

                    DragHandler {
                        id: dragHandler

                        target: null  // the row places the tabs: shown shifted instead
                        onActiveTranslationChanged: {
                            if (active) {
                                element.shift = activeTranslation;
                            }
                        }
                        onActiveChanged: {
                            if (!active) {
                                settings.drop(element, element.index, element.shift);
                                element.shift = Qt.point(0, 0);
                            }
                        }
                    }
                }
            }

            Controls.ToolButton {
                objectName: "addTab"
                icon.name: "list-add"
                display: Controls.AbstractButton.IconOnly
                text: KI18n.i18nc("@action:button", "Add a Tab")
                onClicked: settings.addTab()

                Controls.ToolTip.text: text
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
            }
        }
    }

    Controls.Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: Kirigami.Theme.disabledTextColor
        text: KI18n.i18nc("@info", "Drag a tab to move it. The Albums tab and at least one other tab always stay.")
    }

    Kirigami.PromptDialog {
        id: removeDialog

        objectName: "removeTabDialog"

        property int row: -1
        property string name

        title: KI18n.i18nc("@title:window", "Remove Tab")
        subtitle: KI18n.i18nc("@info %1 is a tab's name", "Remove the tab “%1” and its search query?", name)
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: [
            Kirigami.Action {
                icon.name: "edit-delete-remove"
                text: KI18n.i18nc("@action:button", "Remove")
                onTriggered: {
                    settings.tabs.remove(removeDialog.row);
                    settings.select(settings.selectedRow > removeDialog.row ? settings.selectedRow - 1
                                                                            : settings.selectedRow);
                    removeDialog.close();
                }
            }
        ]
    }
}
