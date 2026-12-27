// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

// A toolbar button that shows its icon only, and its text as the tooltip
Controls.ToolButton {
    display: Controls.AbstractButton.IconOnly

    Controls.ToolTip.text: PlainText.shown(text)
    Controls.ToolTip.visible: hovered
    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
}
