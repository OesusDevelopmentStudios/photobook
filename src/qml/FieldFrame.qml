// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami

// A text field's frame, clearer than the style's, which is faint on some backgrounds
Rectangle {
    required property bool focused

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor
    radius: Kirigami.Units.cornerRadius
    border.width: 1
    border.color: focused ? Kirigami.Theme.focusColor
                          : Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor,
                                                                    Kirigami.Theme.textColor, 0.3)
}
