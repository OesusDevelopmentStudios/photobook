// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.ki18n

Kirigami.Chip {
    id: chip

    required property var modelData  // {"tag", "name", "owner" (may be missing), "change"}
    required property TagRowsEditor editor
    // Not "removed": a property of that name would hide the Chip's removed() signal, and ✕ would do nothing.
    readonly property bool isAdded: modelData.change === TagRowsEditor.Change.Added
    readonly property bool isRemoved: modelData.change === TagRowsEditor.Change.Removed
    readonly property string owner: modelData.owner ?? ""

    function escaped(text: string): string {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
    }

    // The owner dimmed, in brackets: "hero (sample_studio)". '@' is only for typing and searching.
    objectName: "chip_" + modelData.tag
    text: owner === "" ? escaped(modelData.name)
                       : escaped(modelData.name) + " <font color=\"" + Kirigami.Theme.disabledTextColor + "\">("
                         + escaped(owner) + ")</font>"
    labelItem.textFormat: Text.StyledText
    Accessible.name: owner === "" ? modelData.name : KI18n.i18nc("@info:tooltip %1 is a tag, %2 its owner",
                                                                  "%1, owned by %2", modelData.name, owner)
    icon.name: isAdded ? "list-add" : ""
    font.strikeout: isRemoved
    opacity: isRemoved ? 0.6 : 1
    closable: !isRemoved
    checkable: false
    enabled: !editor.busy
    onRemoved: editor.removeTag(modelData.tag)
    onClicked: {
        if (isRemoved) {
            editor.restoreTag(modelData.tag);
        }
    }

    Controls.ToolTip.text: isRemoved ? KI18n.i18nc("@info:tooltip", "Keep this tag")
                                     : owner !== "" ? Accessible.name : ""
    Controls.ToolTip.visible: Controls.ToolTip.text !== "" && hovered
    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
}
