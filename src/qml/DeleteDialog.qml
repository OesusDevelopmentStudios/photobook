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

    title: count === 1 ? KI18n.i18nc("@title:window", "Delete This File?")
                       : KI18n.i18ncp("@title:window", "Delete %1 File?", "Delete %1 Files?", count)
    subtitle: KI18n.i18nc("@info", "Can be restored from admin view.")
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
