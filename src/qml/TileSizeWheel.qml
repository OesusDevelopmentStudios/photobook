// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick

// Ctrl+wheel over a grid resizes its tiles. Accepts touchpads too: some mice report themselves as touchpads.
WheelHandler {
    required property LibraryView libraryView

    target: null
    acceptedModifiers: Qt.ControlModifier
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    onWheel: event => libraryView.resizeTilesBySteps(event.angleDelta.y / 120)  // 120: one notch
}
