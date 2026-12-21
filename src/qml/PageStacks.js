// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

.pragma library

// Back to the open page isWanted(page) picks: the pages above it close. Null if none is open. A page left with Back is
// still in the row, after the current one, but not open.
function returnToPage(pageStack, isWanted) {
    const pages = pageStack.items;
    for (let index = pageStack.currentIndex; index >= 0; --index) {
        const page = pages[index];
        if (isWanted(page)) {
            pageStack.pop(page);
            return page;
        }
    }
    return null;
}

// The same with the properties set; pushed from component if none is open, so that it is never open twice.
function showPage(pageStack, component, isWanted, properties) {
    const page = returnToPage(pageStack, isWanted);
    return page ? Object.assign(page, properties) : pageStack.push(component, properties);
}
