// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQml.Models
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import org.kde.purpose as Purpose

// A menu of KDE's share targets that take a file of this type.
Kirigami.Action {
    id: shareAction

    property string mimeType
    readonly property bool hasTargets: children.length > 0
    // Copy has its own action; Imgur publishes at once, for everyone, without asking.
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

    function listTargets() {
        const listed = [];
        for (let index = 0; index < targets.count; ++index) {
            const target = targets.objectAt(index) as Target;
            if (target && !leftOut.includes(target.pluginId)) {
                listed.push(target);
            }
        }
        children = listed.sort((first, second) => first.text.localeCompare(second.text));
    }
}
