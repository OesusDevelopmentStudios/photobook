// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.ki18n

Kirigami.Chip {
    id: chip

    required property var modelData  // tagEntry()
    required property TagRowsEditor editor
    // Not "removed": a property of that name would hide the Chip's removed() signal, and ✕ would do nothing.
    readonly property bool isAdded: modelData.change === TagRowsEditor.Change.Added
    readonly property bool isRemoved: modelData.change === TagRowsEditor.Change.Removed
    readonly property string owner: modelData.owner
    readonly property bool automatic: modelData.automatic === true  // on every item being edited
    readonly property string ownerText: owner !== "" ? KI18n.i18nc("@info:tooltip %1 is a tag, %2 its owner",
                                                                    "%1, owned by %2", modelData.name, owner) : ""

    function escaped(text: string): string {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
    }

    // The owner dimmed, in brackets: "hero (sample_studio)". '@' is only for typing and searching.
    objectName: "chip_" + modelData.tag
    text: owner === "" ? escaped(modelData.name)
                       : escaped(modelData.name) + " <font color=\"" + Kirigami.Theme.disabledTextColor + "\">("
                         + escaped(owner) + ")</font>"
    labelItem.textFormat: Text.StyledText
    Accessible.name: ownerText || modelData.name
    Accessible.description: automatic ? KI18n.i18nc("@info:tooltip a tag the server added", "Automatic") : ""
    // The chip has one icon, before the name: the mark of an automatic tag, dimmed as the owner
    icon.name: isAdded ? "list-add" : automatic ? "tools-wizard" : ""
    icon.color: automatic && !isAdded ? Kirigami.Theme.disabledTextColor : "transparent"
    font.strikeout: isRemoved
    opacity: isRemoved ? 0.6 : 1
    closable: !isRemoved && modelData.removable !== false
    checkable: false
    enabled: !editor.busy
    onRemoved: editor.removeTag(modelData.tag)
    onClicked: {
        if (isRemoved) {
            editor.restoreTag(modelData.tag);
        }
    }

    Controls.ToolTip.text: isRemoved ? KI18n.i18nc("@info:tooltip", "Restore this tag")
                                     : [PlainText.shown(ownerText), Accessible.description]
                                           .filter(text => text !== "").join("\n")
    Controls.ToolTip.visible: Controls.ToolTip.text !== "" && hovered
    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
}
