// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// A newer photobook-db, as the server's own check found it: shown to every user, since any of them may run the server.
// Its web admin page about the update, or dismissed for good.
Kirigami.InlineMessage {
    id: banner

    required property ServerUpdateNotice notice

    position: Kirigami.InlineMessage.Position.Header
    type: notice.sameLine ? Kirigami.MessageType.Information : Kirigami.MessageType.Warning
    visible: notice.version.length > 0
    text: notice.sameLine
          ? KI18n.i18nc("@info %1 is a version number", "photobook-db %1 is available for the server.",
                        PlainText.shown(notice.version))
          : KI18n.i18nc("@info %1 is a version number",
                        "photobook-db %1 is available for the server. It starts a new line: once the server has "
                        + "it, this Photobook needs updating too before it can connect.",
                        PlainText.shown(notice.version))
    actions: [
        Kirigami.Action {
            icon.name: "network-server"
            text: KI18n.i18nc("@action:button", "Server Management")
            onTriggered: Qt.openUrlExternally(banner.notice.pageUrl)
        },
        Kirigami.Action {
            icon.name: "dialog-close"
            text: KI18n.i18nc("@action:button Not shown again for this version", "Dismiss")
            onTriggered: banner.notice.dismiss()
        }
    ]
}
