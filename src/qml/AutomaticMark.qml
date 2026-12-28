// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// The server gave it, not a user: dimmed, beside what it marks
Kirigami.Icon {
    implicitWidth: Kirigami.Units.iconSizes.small
    implicitHeight: Kirigami.Units.iconSizes.small
    source: "tools-wizard"
    isMask: true
    color: Kirigami.Theme.disabledTextColor

    HoverHandler {
        id: hover
    }

    Accessible.role: Accessible.Graphic
    Accessible.name: Controls.ToolTip.text
    Controls.ToolTip.text: KI18n.i18nc("@info:tooltip a tag or rating the server gave", "Automatic")
    Controls.ToolTip.visible: hover.hovered
    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
}
