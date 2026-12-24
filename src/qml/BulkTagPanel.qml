// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// For the photos and videos, or the albums, that are selected. Each namespace's name above its row, not beside it: the sidebar is narrow.
ColumnLayout {
    id: panel

    required property BulkEditor editor

    readonly property bool forAlbums: editor instanceof BulkAlbumEditor
    readonly property bool tooMany: editor.itemCount > editor.maximumItemCount

    signal clearSelectionRequested()
    signal newAlbumRequested(string typedName)  // from the album field, for editor

    spacing: Kirigami.Units.smallSpacing

    RowLayout {
        Layout.fillWidth: true

        Kirigami.Heading {
            Layout.fillWidth: true
            level: 4
            text: panel.forAlbums
                  ? KI18n.i18ncp("@title:group", "%1 album selected", "%1 albums selected", panel.editor.itemCount)
                  : KI18n.i18ncp("@title:group", "%1 item selected", "%1 items selected", panel.editor.itemCount)
            wrapMode: Text.Wrap
        }

        IconButton {
            icon.name: "edit-select-none"
            text: KI18n.i18nc("@action:button", "Clear Selection")
            enabled: panel.editor.itemCount > 0
            onClicked: panel.clearSelectionRequested()
        }
    }

    Controls.ScrollView {
        id: rowsScroll

        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth

        ColumnLayout {
            width: rowsScroll.availableWidth
            spacing: Kirigami.Units.smallSpacing

            Repeater {
                model: panel.editor.namespaceRows

                delegate: TagRow {
                    Layout.fillWidth: true
                    Layout.bottomMargin: Kirigami.Units.smallSpacing
                    editor: panel.editor
                    offersNewAlbum: !panel.forAlbums
                    onNewAlbumRequested: typedName => panel.newAlbumRequested(typedName)
                }
            }
        }
    }

    Kirigami.InlineMessage {
        Layout.fillWidth: true
        visible: text.length > 0
        type: Kirigami.MessageType.Error
        text: panel.editor.errorMessage
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: panel.tooMany
        text: panel.forAlbums
              ? KI18n.i18nc("@info %1 is the most albums", "At most %1 albums can be changed at once.",
                            panel.editor.maximumItemCount)
              : KI18n.i18nc("@info %1 is the most items", "At most %1 items can be changed at once.",
                            panel.editor.maximumItemCount)
        wrapMode: Text.Wrap
        color: Kirigami.Theme.disabledTextColor
    }

    RowLayout {
        Layout.fillWidth: true

        Controls.Button {
            Layout.fillWidth: true
            objectName: "applyToAll"
            icon.name: "dialog-ok-apply"
            text: panel.forAlbums
                  ? KI18n.i18ncp("@action:button", "Apply to %1 Album", "Apply to %1 Albums", panel.editor.itemCount)
                  : KI18n.i18ncp("@action:button", "Apply to %1 Item", "Apply to %1 Items", panel.editor.itemCount)
            enabled: panel.editor.hasChanges && !panel.editor.busy && !panel.tooMany
                     && panel.editor.itemCount > 0
            onClicked: panel.editor.apply()
        }

        Controls.BusyIndicator {
            Layout.preferredHeight: Kirigami.Units.iconSizes.medium
            Layout.preferredWidth: Kirigami.Units.iconSizes.medium
            visible: running
            running: panel.editor.busy
        }

        Controls.Button {
            icon.name: "edit-clear"
            text: KI18n.i18nc("@action:button Drop the tag changes", "Clear")
            display: Controls.AbstractButton.IconOnly
            enabled: panel.editor.hasChanges && !panel.editor.busy
            onClicked: panel.editor.clear()

            Controls.ToolTip.text: KI18n.i18nc("@info:tooltip", "Drop these changes")
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
    }
}
