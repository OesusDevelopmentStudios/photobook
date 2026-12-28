// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

.pragma library

// Names and the server's messages, shown as they are where a text cannot be set to Text.PlainText: in tooltips, menus,
// dialogs, messages and notifications. These would read "<b>" as bold, and get the picture an "<img>" names from any
// address. An invisible character that joins words, after each "<", keeps it from being the start of a tag.
function shown(text) {
    return text.replace(/</g, "<\u2060");
}
