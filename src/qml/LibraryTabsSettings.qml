// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// The library page's tabs, in their order: dragging one moves it, its × removes it after asking (Delete does too for
// the selected one), and + adds a media tab. A click selects a tab, to be edited below: its name, its kind (media or
// albums) and the search query that is its filter, over the media's tags or the albums' own. The last tab of each kind
// stays, with its kind. Every change is saved at once, on this computer; a query only once the server has taken it.
ColumnLayout {
    id: settings

    required property LibraryTabList tabs
    required property SearchSuggestions searchSuggestions
    required property SearchSuggestions albumSearchSuggestions
    required property TabQueryCheck queryCheck

    property int selectedRow: 0
    property int dragStart: -1  // where the dragged tab was
    property point dragScenePosition
    readonly property bool moving: tabs.movingRow >= 0

    // The selected tab as saved
    property string savedName
    property string savedQuery
    property bool albumsSelected: false
    // Whether a tab may go or change its kind depends on the others': this changes with any of them.
    property int tabsRevision: 0

    // Whose query the server was last asked about, and whether it was typed here, to be saved if taken; -1: none
    property int checkedRow: -1
    property bool checkingEdit: false
    property string checkedQuery

    function readSelected() {
        const tab = tabs.tabAt(selectedRow);
        savedName = tab.name ?? "";
        savedQuery = tab.query ?? "";
        albumsSelected = tab.kind === LibraryTabList.Kind.Albums;
    }

    // The selected tab in the fields, and what its query holds; an edit still being checked is answered first.
    function showSelected() {
        readSelected();
        nameField.text = savedName;
        kindBox.currentIndex = albumsSelected ? 1 : 0;
        queryField.setText(savedQuery, savedQuery.length);
        if (queryCheck.checking && checkingEdit) {
            return;
        }
        checkQuery(selectedRow, savedQuery, false);
    }

    function select(row: int) {
        saveName();
        checkTypedQuery();
        selectedRow = Math.max(0, Math.min(row, tabs.count - 1));
        showSelected();
    }

    // The tabs keep no empty name: the saved one comes back.
    function saveName() {
        tabs.updateTab(selectedRow, nameField.text, savedQuery);
        readSelected();
        nameField.text = savedName;
    }

    function checkQuery(row: int, query: string, edit: bool) {
        checkedRow = row;
        checkingEdit = edit;
        checkedQuery = query.trim();
        queryCheck.check(query, tabs.tabAt(row).kind);
    }

    // The query typed, unless it is saved or was already asked about
    function checkTypedQuery() {
        const typed = queryField.text.trim();
        if (typed === savedQuery || (checkedRow === selectedRow && typed === checkedQuery)) {
            return;
        }
        checkQuery(selectedRow, typed, true);
    }

    // The server took the query: an edit is kept. The selection may have moved on meanwhile.
    function takeCheckedQuery(query: string) {
        if (checkingEdit && checkedRow >= 0) {
            tabs.updateTab(checkedRow, tabs.tabAt(checkedRow).name, query);
            checkingEdit = false;
        }
        if (checkedRow === selectedRow) {
            readSelected();
        } else {
            showSelected();
        }
    }

    // A refused edit of a tab no longer selected: the message names it. One of the selected tab: the query stays typed.
    function refusalText(): string {
        if (checkedRow < 0 || checkedRow === selectedRow) {
            return queryCheck.errorMessage;
        }
        return KI18n.i18nc("@info %1 is a tab's name, %2 why its search query was refused",
                           "The tab “%1” keeps its search query. %2", tabs.tabAt(checkedRow).name ?? "",
                           queryCheck.errorMessage);
    }

    function addTab() {
        const row = tabs.addMediaTab(KI18n.i18nc("@title:tab The name a new tab starts with", "New Tab"), "");
        if (row >= 0) {
            select(row);
        }
    }

    // What was asked about it goes with it.
    function removeTab(row: int) {
        saveName();
        checkTypedQuery();
        if (!tabs.remove(row)) {
            return;
        }
        if (checkedRow === row) {
            checkedRow = -1;
            checkingEdit = false;
            queryCheck.clear();
        } else if (checkedRow > row) {
            --checkedRow;
        }
        selectedRow = Math.max(0, Math.min(selectedRow > row ? selectedRow - 1 : selectedRow, tabs.count - 1));
        showSelected();
        removeDialog.close();
    }

    // The filter stays and is asked about again, now as the other kind's; the sort goes back to the kind's first.
    function changeKind(kind: int) {
        saveName();
        if (tabs.setKind(selectedRow, kind)) {
            checkedRow = -1;
            checkingEdit = false;
            showSelected();
        }
    }

    function askToRemove(row: int) {
        if (tabs.isRemovable(row)) {
            removeDialog.row = row;
            removeDialog.name = tabs.tabAt(row).name;
            removeDialog.open();
        }
    }

    // The selected row after the tab at `from` went to `to`
    function rowAfterMove(row: int, from: int, to: int): int {
        if (row === from) {
            return to;
        }
        if (from < row && row <= to) {
            return row - 1;
        }
        if (to <= row && row < from) {
            return row + 1;
        }
        return row;
    }

    function startDrag(row: int) {
        saveName();
        checkTypedQuery();
        if (tabs.startMove(row)) {
            dragStart = row;
        }
    }

    // The tab nearest the pointer gives the dragged one its place, once the pointer is in that tab's half away from the
    // dragged one: tabs of different widths would otherwise swap back and forth. Near: on it, or less than a tab's
    // height off, as a hand drifts.
    function moveDrag(scenePosition: point) {
        dragScenePosition = scenePosition;
        if (!moving) {
            return;
        }

        const pointer = elements.mapFromItem(null, scenePosition);
        const dragged = tabs.movingRow;
        let nearest = -1;
        let nearestDistance = Infinity;
        for (let row = 0; row < repeater.count; ++row) {
            const other = repeater.itemAt(row);
            const dx = Math.max(other.x - pointer.x, 0, pointer.x - other.x - other.width);
            const dy = Math.max(other.y - pointer.y, 0, pointer.y - other.y - other.height);
            const distance = Math.hypot(dx, dy);
            if (distance < nearestDistance) {
                nearest = row;
                nearestDistance = distance;
            }
        }

        const other = repeater.itemAt(nearest);
        if (nearest < 0 || nearest === dragged || nearestDistance > other.height) {
            return;
        }

        const centre = other.x + other.width / 2;
        if ((nearest < dragged && pointer.x < centre) || (nearest > dragged && pointer.x >= centre)) {
            selectedRow = rowAfterMove(selectedRow, dragged, nearest);
            checkedRow = rowAfterMove(checkedRow, dragged, nearest);
            tabs.previewMove(nearest);
        }
    }

    function endDrag() {
        tabs.finishMove();  // nothing after Escape
    }

    function cancelDrag() {
        selectedRow = rowAfterMove(selectedRow, tabs.movingRow, dragStart);
        checkedRow = rowAfterMove(checkedRow, tabs.movingRow, dragStart);
        tabs.cancelMove();
    }

    spacing: Kirigami.Units.largeSpacing

    FocusScope {
        id: tabArea

        objectName: "tabElements"
        Layout.fillWidth: true
        implicitHeight: elements.implicitHeight
        activeFocusOnTab: true

        Keys.onDeletePressed: settings.askToRemove(settings.selectedRow)

        Flow {
            id: elements

            width: parent.width
            spacing: Kirigami.Units.smallSpacing

            // The tabs make room for the dragged one, as the album's items do.
            move: Transition {
                NumberAnimation {
                    properties: "x,y"
                    duration: Kirigami.Units.shortDuration
                    easing.type: Easing.OutCubic
                }
            }

            Repeater {
                id: repeater

                model: settings.tabs

                delegate: Controls.Frame {
                    id: element

                    required property int index
                    required property string name
                    required property string iconName

                    readonly property bool selected: index === settings.selectedRow
                    readonly property bool dragged: index === settings.tabs.movingRow
                    readonly property alias cursorShape: grabHover.cursorShape

                    objectName: "tabElement_" + index
                    opacity: dragged ? 0.35 : 1  // where it will land; a copy follows the pointer
                    padding: Kirigami.Units.smallSpacing
                    leftPadding: Kirigami.Units.largeSpacing
                    Accessible.role: Accessible.ListItem
                    Accessible.name: name
                    Accessible.selected: selected

                    background: Rectangle {
                        radius: Kirigami.Units.cornerRadius
                        color: element.selected ? Qt.alpha(Kirigami.Theme.highlightColor, 0.25)
                                                : Kirigami.Theme.alternateBackgroundColor
                        border.width: element.selected ? 2 : 1
                        border.color: element.selected ? Kirigami.Theme.highlightColor
                                                       : Qt.alpha(Kirigami.Theme.textColor, 0.25)
                    }

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Kirigami.Icon {
                            objectName: "tabIcon_" + element.index
                            implicitWidth: Kirigami.Units.iconSizes.small
                            implicitHeight: Kirigami.Units.iconSizes.small
                            source: element.iconName
                        }

                        Controls.Label {
                            Layout.preferredHeight: removeButton.implicitHeight  // as tall with or without ×
                            verticalAlignment: Text.AlignVCenter
                            text: element.name
                            textFormat: Text.PlainText
                        }

                        // Only where a tab may go: not the last of its kind
                        IconButton {
                            id: removeButton

                            objectName: "removeTab_" + element.index
                            visible: settings.tabsRevision >= 0 && settings.tabs.isRemovable(element.index)
                            icon.name: "window-close"
                            icon.width: Kirigami.Units.iconSizes.small
                            icon.height: Kirigami.Units.iconSizes.small
                            text: KI18n.i18nc("@action:button %1 is a tab's name", "Remove %1", element.name)
                            onClicked: settings.askToRemove(element.index)

                            HoverHandler {
                                cursorShape: Qt.ArrowCursor  // a button, not a handle
                            }
                        }
                    }

                    // A hand to show it can be grabbed, closed while it is
                    HoverHandler {
                        id: grabHover

                        cursorShape: settings.moving ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                    }

                    TapHandler {
                        onTapped: {
                            settings.select(element.index);
                            elements.parent.forceActiveFocus();
                        }
                    }

                    DragHandler {
                        target: null  // the row places the tabs: it makes room instead
                        cursorShape: Qt.ClosedHandCursor
                        onActiveChanged: active ? settings.startDrag(element.index) : settings.endDrag()
                        onCentroidChanged: {
                            if (active) {
                                settings.moveDrag(centroid.scenePosition);
                            }
                        }
                    }
                }
            }

            IconButton {
                objectName: "addTab"
                icon.name: "list-add"
                text: KI18n.i18nc("@action:button", "Add a Tab")
                onClicked: settings.addTab()
            }
        }

        // The dragged tab's name at the pointer
        Rectangle {
            objectName: "draggedTab"

            readonly property point position: tabArea.mapFromItem(null, settings.dragScenePosition)

            visible: settings.moving
            z: 1
            x: position.x - width / 2
            y: position.y - height / 2
            width: draggedName.implicitWidth + Kirigami.Units.largeSpacing * 2
            height: draggedName.implicitHeight + Kirigami.Units.smallSpacing * 2
            radius: Kirigami.Units.cornerRadius
            color: Kirigami.Theme.highlightColor
            opacity: 0.9

            Controls.Label {
                id: draggedName

                anchors.centerIn: parent
                text: settings.moving ? settings.tabs.tabAt(settings.tabs.movingRow).name : ""
                textFormat: Text.PlainText
                color: Kirigami.Theme.highlightedTextColor
            }
        }
    }

    Kirigami.Separator {
        Layout.fillWidth: true
    }

    SettingsField {
        label: KI18n.i18nc("@label", "Name:")

        Controls.TextField {
            id: nameField

            objectName: "tabNameField"
            Layout.fillWidth: true
            onEditingFinished: settings.saveName()

            background: FieldFrame {
                focused: nameField.activeFocus
            }
        }
    }

    SettingsField {
        label: KI18n.i18nc("@label:listbox What a library tab shows: photos and videos, or albums", "Kind:")

        // Set, not bound: choosing an entry would end a binding.
        Controls.ComboBox {
            id: kindBox

            objectName: "tabKindBox"
            model: [KI18n.i18nc("@item:inlistbox A library tab of photos and videos", "Media"),
                    KI18n.i18nc("@item:inlistbox A library tab of albums", "Albums")]
            enabled: settings.tabsRevision >= 0 && settings.tabs.mayChangeKind(settings.selectedRow)
            onActivated: index => settings.changeKind(index === 1 ? LibraryTabList.Kind.Albums
                                                                  : LibraryTabList.Kind.Media)
        }
    }

    // What the tab shows: what this search finds, as typed in the library's search field of its kind.
    SettingsField {
        objectName: "tabQuerySettings"
        label: KI18n.i18nc("@label A search query a library tab shows the results of", "Tab filter:")

        LibrarySearchField {
            id: queryField

            objectName: "tabQueryField"
            Layout.fillWidth: true
            searchSuggestions: settings.albumsSelected ? settings.albumSearchSuggestions : settings.searchSuggestions
            searchedText: settings.savedQuery
            offersHelp: !settings.albumsSelected  // its examples are the media's
            helpText: KI18n.i18nc("@action:button", "Help")
            onSearchRequested: settings.checkTypedQuery()
            onHelpRequested: searchHelp.open()
            onActiveFocusChanged: {
                if (!activeFocus) {
                    settings.checkTypedQuery();
                }
            }
        }

        Kirigami.InlineMessage {
            objectName: "tabQueryError"
            Layout.fillWidth: true
            visible: settings.queryCheck.errorMessage.length > 0
            type: Kirigami.MessageType.Error
            text: PlainText.shown(settings.refusalText())
        }

        RowLayout {
            spacing: Kirigami.Units.smallSpacing

            Controls.BusyIndicator {
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                visible: settings.queryCheck.checking
                running: visible
            }

            Controls.Label {
                objectName: "tabMediaCount"
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Kirigami.Theme.disabledTextColor
                visible: text.length > 0
                text: settings.queryCheck.checking || settings.queryCheck.count < 0
                      || settings.checkedRow !== settings.selectedRow
                      ? ""
                      : settings.queryCheck.countsAlbums
                        ? KI18n.i18ncp("@info What a library tab holds", "%1 album", "%1 albums",
                                       settings.queryCheck.count)
                        : KI18n.i18ncp("@info What a library tab holds", "%1 photo or video",
                                       "%1 photos and videos", settings.queryCheck.count)
            }
        }
    }

    SearchHelpSheet {
        id: searchHelp
    }

    Connections {
        target: settings.queryCheck

        function onAccepted(query: string) {
            settings.takeCheckedQuery(query);
        }
    }

    // A tab changed from outside this page
    Connections {
        target: settings.tabs

        function onDataChanged() {
            ++settings.tabsRevision;
            settings.readSelected();
        }

        function onCountChanged() {
            ++settings.tabsRevision;
        }
    }

    Component.onCompleted: showSelected()

    Shortcut {
        sequences: [StandardKey.Cancel]
        enabled: settings.moving
        onActivated: settings.cancelDrag()
    }

    Kirigami.PromptDialog {
        id: removeDialog

        objectName: "removeTabDialog"

        property int row: -1
        property string name

        title: KI18n.i18nc("@title:window", "Remove Tab")
        subtitle: KI18n.i18nc("@info %1 is a tab's name", "Remove the tab “%1” and its search query?",
                              PlainText.shown(name))
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: [
            Kirigami.Action {
                icon.name: "edit-delete-remove"
                text: KI18n.i18nc("@action:button", "Remove")
                onTriggered: settings.removeTab(removeDialog.row)
            }
        ]
    }
}
