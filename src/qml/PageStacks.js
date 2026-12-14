// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

.pragma library

// The open page isWanted(page) picks, given the properties; the pages above it close. Pushed from component if none
// is open, so that it is never open twice.
function showPage(pageStack, component, isWanted, properties) {
    const pages = pageStack.items;
    for (let index = pages.length - 1; index >= 0; --index) {
        const page = pages[index];
        if (isWanted(page)) {
            pageStack.pop(page);
            Object.assign(page, properties);
            return page;
        }
    }
    return pageStack.push(component, properties);
}
