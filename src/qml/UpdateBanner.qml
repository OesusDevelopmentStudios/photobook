// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// A newer Photobook, as the app's own update check found it: its release page, or dismissed for good.
Kirigami.InlineMessage {
    id: banner

    required property UpdateCheck updateCheck

    position: Kirigami.InlineMessage.Position.Header
    type: Kirigami.MessageType.Information
    visible: updateCheck.noticeVersion.length > 0
    text: KI18n.i18nc("@info %1 is a version number", "Photobook %1 is available.", updateCheck.noticeVersion)
    actions: [
        Kirigami.Action {
            icon.name: "globe"
            text: KI18n.i18nc("@action:button", "Release Page")
            onTriggered: Qt.openUrlExternally(banner.updateCheck.releaseUrl)
        },
        Kirigami.Action {
            icon.name: "dialog-close"
            text: KI18n.i18nc("@action:button Not shown again for this version", "Dismiss")
            onTriggered: banner.updateCheck.dismiss()
        }
    ]
}
