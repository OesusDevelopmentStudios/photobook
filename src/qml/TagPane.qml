// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

Rectangle {
    id: pane

    required property ItemTagsEditor tagEditor
    required property TagPaneLayout layout

    property Component editDetails: null  // above the tags while editing, e.g. an album's tag
    property bool offersNewAlbum: false  // the album field has a button for a new album: newAlbumRequested()
    property bool withButtons: true  // Edit, Save and Cancel; else they are elsewhere on the page
    property bool withLinks: true  // a click on a tag leads to its search, or to the album

    readonly property bool editing: tagEditor.editing

    signal tagSearchRequested(string text)
    signal albumOverviewRequested(string albumName)
    signal newAlbumRequested(string typedName)

    // "general:summer" is just "summer" in a search; a name with ':' keeps its namespace, so no part of it is read
    // as one.
    function searchTextFor(tag: string): string {
        const general = "general:";
        const name = tag.slice(general.length);
        return tag.startsWith(general) && !name.includes(":") ? name : tag;
    }

    function shortCount(count: int): string {
        if (count < 1000) {
            return String(count);
        }
        const millions = count >= 999500;  // 999.5k would round to 1000k
        const value = millions ? count / 1000000 : count / 1000;
        const oneDecimal = value < 9.95;  // 9,999 is 10k, not 10.0k
        const shown = Qt.locale().toString(oneDecimal ? value : Math.round(value), "f", oneDecimal ? 1 : 0);
        return millions ? KI18n.i18nc("@info A number of photos and videos in millions, e.g. 4.5m", "%1m", shown)
                        : KI18n.i18nc("@info A number of photos and videos in thousands, e.g. 1.2k", "%1k", shown);
    }

    function heading(namespaceName: string): string {
        const words = namespaceName.replace(/_/g, " ");
        return words.charAt(0).toUpperCase() + words.slice(1);
    }

    // The built-in namespaces in the theme's named colours, so they suit light and dark; the others plain
    function tagColor(namespaceName: string): color {
        switch (namespaceName) {
        case "author":
            return Kirigami.Theme.neutralTextColor;
        case "character":
            return Kirigami.Theme.positiveTextColor;
        case "album":
            return Kirigami.Theme.linkColor;
        case "category":
            return Kirigami.Theme.visitedLinkColor;
        case "rating":
            return Kirigami.Theme.negativeTextColor;
        case "meta":
            return Kirigami.Theme.activeTextColor;
        }
        return Kirigami.Theme.textColor;
    }

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    component LineButton: IconButton {
        implicitWidth: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing * 2
        implicitHeight: implicitWidth
        padding: Kirigami.Units.smallSpacing / 2
        icon.width: Kirigami.Units.iconSizes.small
        icon.height: Kirigami.Units.iconSizes.small
    }

    component TagMark: AutomaticMark {
        required property var entry  // tagEntry()

        objectName: "automatic_" + (entry.tag ?? "")
        visible: entry.automatic === true
    }

    // An automatic tag: kept, it becomes the user's when saved; pressed again, it stays automatic
    component KeepButton: LineButton {
        required property var entry  // tagEntry()
        readonly property bool keeping: entry.keeping === true
        readonly property bool wanted: entry.change !== TagRowsEditor.Change.Removed
                                       && (entry.automatic === true || keeping)

        objectName: "keep_" + (entry.tag ?? "")
        enabled: !pane.tagEditor.busy
        icon.name: keeping ? "edit-undo" : "checkmark"
        text: keeping ? KI18n.i18nc("@action:button", "Leave This Tag Automatic")
                      : KI18n.i18nc("@action:button", "Keep This Automatic Tag")
        onClicked: pane.tagEditor.setKept(entry.tag, !keeping)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing
        anchors.rightMargin: Kirigami.Units.smallSpacing  // room for the scroll bar
        spacing: Kirigami.Units.smallSpacing

        Loader {
            Layout.fillWidth: true
            Layout.rightMargin: Kirigami.Units.smallSpacing
            visible: active
            active: pane.editing && pane.editDetails !== null
            sourceComponent: pane.editDetails
        }

        ListView {
            id: sections

            objectName: "tagSections"
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: pane.tagEditor.namespaceRows
            clip: true
            spacing: Kirigami.Units.smallSpacing

            Controls.ScrollBar.vertical: Controls.ScrollBar {}

            delegate: ColumnLayout {
                id: section

                required property string namespaceName
                required property var tags
                required property bool editable
                required property bool dropdown
                required property bool fixedValues
                required property bool mandatory
                required property bool keepable
                required property string noneText
                required property var options
                required property string value
                required property bool changed

                readonly property bool folded: pane.layout.foldedNamespaces.includes(namespaceName)
                readonly property bool withControls: pane.editing && editable
                readonly property real indent: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing
                property bool adding: false

                width: ListView.view.width - Kirigami.Units.largeSpacing  // clear of the scroll bar
                spacing: 0

                Controls.AbstractButton {
                    id: headingButton

                    objectName: "heading_" + section.namespaceName
                    Layout.fillWidth: true
                    text: section.folded
                          ? KI18n.i18nc("@title %1 is a namespace, %2 how many tags the item has in it", "%1 (%2)",
                                        pane.heading(section.namespaceName), section.tags.length)
                          : pane.heading(section.namespaceName)
                    onClicked: pane.layout.setFolded(section.namespaceName, !section.folded)

                    Accessible.role: Accessible.Button
                    Accessible.name: text

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Kirigami.Icon {
                            implicitWidth: Kirigami.Units.iconSizes.small
                            implicitHeight: Kirigami.Units.iconSizes.small
                            source: section.folded ? "arrow-right" : "arrow-down"
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: headingButton.text
                            font.bold: true
                            elide: Text.ElideRight
                        }
                    }

                    background: Rectangle {
                        radius: Kirigami.Units.cornerRadius
                        color: headingButton.hovered ? Qt.alpha(Kirigami.Theme.highlightColor, 0.22) : "transparent"
                        border.width: headingButton.visualFocus ? 1 : 0
                        border.color: Kirigami.Theme.highlightColor
                    }
                }

                // A dropdown's value the server added is marked and kept as a tag on a line of its own is.
                RowLayout {
                    id: valueLine

                    // At most one of a dropdown's tags is not removed: its value
                    readonly property var valueTag: section.dropdown ? section.tags.find(
                                                        tag => tag.change !== TagRowsEditor.Change.Removed) ?? {} : {}

                    Layout.fillWidth: true
                    Layout.leftMargin: section.indent
                    visible: section.withControls && section.dropdown && !section.folded
                    spacing: Kirigami.Units.smallSpacing

                    TagValueBox {
                        objectName: "valueBox_" + section.namespaceName
                        Layout.fillWidth: true
                        editor: pane.tagEditor
                        namespaceName: section.namespaceName
                        noneText: section.noneText
                        options: section.options
                        value: section.value
                        changed: section.changed
                        fixedValues: section.fixedValues
                        mandatory: section.mandatory
                        keepable: section.keepable
                    }

                    TagMark {
                        entry: valueLine.valueTag
                    }

                    KeepButton {
                        entry: valueLine.valueTag
                        visible: wanted
                    }
                }

                Repeater {
                    model: section.folded || (section.withControls && section.dropdown) ? [] : section.tags

                    // A long name gives way to the count and the button.
                    delegate: Row {
                        id: tagLine

                        required property var modelData
                        readonly property bool isAdded: modelData.change === TagRowsEditor.Change.Added
                        readonly property bool isRemoved: modelData.change === TagRowsEditor.Change.Removed

                        Layout.leftMargin: section.indent
                        // As tall as the line's content; the count's baseline anchor would make the row taller.
                        Layout.preferredHeight: removeButton.visible || keepButton.visible
                                                ? removeButton.implicitHeight : name.implicitHeight
                        spacing: Kirigami.Units.smallSpacing

                        Kirigami.Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            implicitWidth: Kirigami.Units.iconSizes.small
                            implicitHeight: Kirigami.Units.iconSizes.small
                            visible: tagLine.isAdded
                            source: "list-add"
                        }

                        Controls.Label {
                            id: name

                            objectName: "tag_" + tagLine.modelData.tag
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth,
                                            section.width - section.indent - count.implicitWidth
                                            - (removeButton.visible ? removeButton.implicitWidth : 0)
                                            - (keepButton.visible ? keepButton.implicitWidth : 0)
                                            - (tagLine.isAdded ? Kirigami.Units.iconSizes.small : 0)
                                            - (owner.visible ? owner.implicitWidth + tagLine.spacing : 0)
                                            - (automaticMark.visible ? automaticMark.width + tagLine.spacing : 0)
                                            - tagLine.spacing * 3)
                            text: tagLine.modelData.name.replace(/_/g, " ")
                            color: pane.tagColor(section.namespaceName)
                            font.strikeout: tagLine.isRemoved
                            font.underline: nameHover.hovered
                            opacity: tagLine.isRemoved ? 0.6 : 1
                            elide: Text.ElideRight

                            HoverHandler {
                                id: nameHover

                                enabled: !pane.editing && pane.withLinks
                                cursorShape: Qt.PointingHandCursor
                            }

                            TapHandler {
                                enabled: !pane.editing && pane.withLinks
                                onTapped: {
                                    if (section.namespaceName === "album") {
                                        pane.albumOverviewRequested(tagLine.modelData.name);
                                    } else {
                                        pane.tagSearchRequested(pane.searchTextFor(tagLine.modelData.tag));
                                    }
                                }
                            }
                        }

                        // Its owner, dimmed, in brackets: "hero (sample studio)". '@' is only for typing and searching.
                        Controls.Label {
                            id: owner

                            objectName: "owner_" + tagLine.modelData.tag
                            anchors.baseline: name.baseline
                            visible: text !== ""
                            text: tagLine.modelData.owner ? "(" + tagLine.modelData.owner.replace(/_/g, " ") + ")" : ""
                            color: Kirigami.Theme.disabledTextColor
                            font.strikeout: tagLine.isRemoved
                            opacity: name.opacity
                        }

                        TagMark {
                            id: automaticMark

                            entry: tagLine.modelData
                            anchors.verticalCenter: parent.verticalCenter
                            opacity: name.opacity
                        }

                        Controls.Label {
                            id: count

                            objectName: "count_" + tagLine.modelData.tag
                            anchors.baseline: name.baseline  // the smaller font on the name's line
                            visible: tagLine.modelData.count >= 0  // until the counts arrive, the names alone
                            text: pane.shortCount(tagLine.modelData.count)
                            color: Kirigami.Theme.disabledTextColor
                            font: Kirigami.Theme.smallFont
                        }

                        KeepButton {
                            id: keepButton

                            entry: tagLine.modelData
                            anchors.verticalCenter: parent.verticalCenter
                            visible: section.withControls && wanted
                        }

                        LineButton {
                            id: removeButton

                            objectName: "remove_" + tagLine.modelData.tag
                            anchors.verticalCenter: parent.verticalCenter
                            visible: section.withControls && tagLine.modelData.removable !== false
                            enabled: !pane.tagEditor.busy
                            icon.name: tagLine.isRemoved ? "edit-undo" : "edit-delete-remove"
                            text: tagLine.isRemoved ? KI18n.i18nc("@action:button", "Restore This Tag")
                                                    : KI18n.i18nc("@action:button", "Remove This Tag")
                            onClicked: tagLine.isRemoved ? pane.tagEditor.restoreTag(tagLine.modelData.tag)
                                                         : pane.tagEditor.removeTag(tagLine.modelData.tag)
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: section.indent
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    visible: section.withControls && !section.dropdown && !section.folded && section.adding
                    spacing: Kirigami.Units.smallSpacing

                    // Enter adds and keeps it open; Escape or the focus moving elsewhere closes it. What is typed and
                    // not added stays a change.
                    TagNameField {
                        id: addField

                        objectName: "addField_" + section.namespaceName
                        Layout.fillWidth: true
                        editor: pane.tagEditor
                        namespaceName: section.namespaceName

                        onEscapePressed: event => {
                            section.adding = false;
                            event.accepted = true;  // not the viewer's Escape
                        }
                        onActiveFocusChanged: {
                            if (!activeFocus) {
                                section.adding = false;
                            }
                        }
                    }

                    // Takes no focus: the field would close under the pointer before the click ends.
                    LineButton {
                        objectName: "newAlbum_" + section.namespaceName
                        visible: section.namespaceName === "album" && pane.offersNewAlbum
                        enabled: !pane.tagEditor.busy
                        focusPolicy: Qt.NoFocus
                        icon.name: "list-add"
                        text: KI18n.i18nc("@action:button", "New Album…")
                        onClicked: pane.newAlbumRequested(addField.text)
                    }
                }

                LineButton {
                    objectName: "add_" + section.namespaceName
                    Layout.leftMargin: Kirigami.Units.iconSizes.small
                    visible: section.withControls && !section.dropdown && !section.folded && !section.adding
                    enabled: !pane.tagEditor.busy
                    icon.name: "list-add"
                    text: KI18n.i18nc("@action:button %1 is a namespace", "Add a Tag to %1",
                                      pane.heading(section.namespaceName))
                    onClicked: {
                        section.adding = true;
                        addField.forceActiveFocus();
                    }
                }
            }
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: pane.editing && pane.tagEditor.errorMessage.length > 0
            type: Kirigami.MessageType.Error
            text: pane.tagEditor.errorMessage
        }

        // At the end of the pane, also when its sections scroll
        RowLayout {
            Layout.fillWidth: true
            visible: pane.withButtons
            spacing: Kirigami.Units.smallSpacing

            Controls.Button {
                objectName: "editTags"
                Layout.fillWidth: true
                visible: !pane.editing
                enabled: pane.tagEditor.canEdit
                icon.name: "document-edit"
                text: KI18n.i18nc("@action:button", "Edit Tags")
                onClicked: pane.tagEditor.startEditing()
            }

            Controls.BusyIndicator {
                Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                visible: running
                running: pane.tagEditor.busy
            }

            Controls.Button {
                objectName: "saveTags"
                Layout.fillWidth: true
                visible: pane.editing
                enabled: pane.tagEditor.hasChanges && !pane.tagEditor.busy
                icon.name: "dialog-ok-apply"
                text: KI18n.i18nc("@action:button Save the tag changes", "Save")
                onClicked: pane.tagEditor.save()
            }

            Controls.Button {
                objectName: "cancelTags"
                Layout.fillWidth: true
                visible: pane.editing
                enabled: !pane.tagEditor.busy
                icon.name: "dialog-cancel"
                text: KI18n.i18nc("@action:button Drop the tag changes", "Cancel")
                onClicked: pane.tagEditor.cancel()
            }
        }
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 2
        visible: !pane.editing && sections.count === 0
        icon.name: "tag"
        text: KI18n.i18nc("@info:placeholder", "No tags")
    }
}
