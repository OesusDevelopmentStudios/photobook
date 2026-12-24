// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQml.Models
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import org.kde.purpose as Purpose

// A menu of Copy and KDE's share targets that take a file of this type.
Kirigami.Action {
    id: shareAction

    required property Kirigami.Action copy
    property string mimeType
    // Copy copies more than the clipboard target, which gives only the address; Imgur publishes at once, for everyone, without asking.
    readonly property list<string> leftOut: ["clipboardplugin", "imgurplugin"]

    signal targetChosen(string target)  // the name of its plugin

    icon.name: "document-share"
    text: KI18n.i18nc("@action:intoolbar", "Share")

    component Target: Kirigami.Action {
        required property string display
        required property string iconName
        required property string pluginId

        icon.name: iconName
        text: display
        onTriggered: shareAction.targetChosen(pluginId)
    }

    readonly property Instantiator targets: Instantiator {
        model: Purpose.PurposeAlternativesModel {
            pluginType: "Export"
            // The type alone decides which targets there are, so stepping between photos does not look again.
            readonly property var fileOfType: ({urls: ["file:///"], mimeType: shareAction.mimeType})
            inputData: fileOfType
        }

        delegate: Target {}

        onObjectAdded: Qt.callLater(shareAction.listTargets)
        onObjectRemoved: Qt.callLater(shareAction.listTargets)
    }

    readonly property Kirigami.Action copySeparator: Kirigami.Action {
        separator: true
    }

    Component.onCompleted: listTargets()  // Copy, even where KDE has no targets

    function listTargets() {
        const listed = [];
        for (let index = 0; index < targets.count; ++index) {
            const target = targets.objectAt(index) as Target;
            if (target && !leftOut.includes(target.pluginId)) {
                listed.push(target);
            }
        }
        listed.sort((first, second) => first.text.localeCompare(second.text));
        children = listed.length > 0 ? [copy, copySeparator, ...listed] : [copy];
    }
}
