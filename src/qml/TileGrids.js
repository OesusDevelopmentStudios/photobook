// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

.pragma library
.import QtQuick as QtQuick

// Keeps the top tile in view: a new tile size reflows the grid, which would otherwise jump away.
function resizeKeepingTopTile(grid, resize) {
    const topIndex = grid.indexAt(grid.cellWidth / 2, grid.contentY + grid.cellHeight / 2);
    resize();
    grid.forceLayout();
    grid.positionViewAtIndex(topIndex, QtQuick.GridView.Beginning);  // none for -1, no tile in view
}
