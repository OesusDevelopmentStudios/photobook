// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick.Controls as Controls
import org.kde.ki18n

// Starts selecting items of a grid for their tags, and asks to stop
Controls.Button {
    required property SelectableList items

    signal stopRequested()  // the window asks first about unapplied changes

    icon.name: items.selecting ? "dialog-ok" : "tag-edit"
    text: items.selecting ? KI18n.i18nc("@action:button Stop selecting items for their tags", "Done")
                          : KI18n.i18nc("@action:button", "Edit Tags")
    onClicked: items.selecting ? stopRequested() : items.startSelecting()
}
