// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// Asks before library items are deleted on the server; an admin can still bring them back for a while.
Kirigami.PromptDialog {
    id: dialog

    property int count: 1

    signal deleteConfirmed()

    title: count === 1 ? KI18n.i18nc("@title:window", "Delete This Photo or Video?")
                       : KI18n.i18ncp("@title:window", "Delete %1 Photo or Video?", "Delete %1 Photos and Videos?",
                                      count)
    subtitle: KI18n.i18ncp("@info", "Nobody sees it any more. An admin can bring it back within 7 days.",
                           "Nobody sees them any more. An admin can bring them back within 7 days.", count)
    standardButtons: Kirigami.Dialog.Cancel
    customFooterActions: [
        Kirigami.Action {
            icon.name: "edit-delete"
            text: KI18n.i18nc("@action:button", "Delete")
            onTriggered: {
                dialog.deleteConfirmed();
                dialog.close();
            }
        }
    ]
}
