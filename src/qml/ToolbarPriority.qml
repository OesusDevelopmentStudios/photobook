// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami

// Labels collapse to icons first, then whole groups move to the overflow menu, least important first;
// Kirigami alone would move the rightmost actions first, whatever they are, and keep the labels.
QtObject {
    id: priority

    // Most important first; each group is a list of {action, labelled} whose actions come and go together.
    required property var groups
    required property real availableWidth
    required property real iconButtonWidth
    required property real labelOverhead
    required property font font
    property real spacing: Kirigami.Units.smallSpacing
    // Actions in no group, e.g. a running upload's, count as icons.
    property list<QtObject> allActions

    readonly property var collapseOrder: {
        const order = [];
        for (let group = groups.length - 1; group >= 0; --group) {
            for (let index = groups[group].length - 1; index >= 0; --index) {
                if (groups[group][index].labelled) {
                    order.push(groups[group][index].action);
                }
            }
        }
        return order;
    }

    readonly property var arrangement: {
        for (let collapsed = 0; collapsed <= collapseOrder.length; ++collapsed) {
            if (neededWidth(collapsed, 0) <= availableWidth) {
                return {collapsedLabels: collapsed, hiddenGroups: 0};
            }
        }
        for (let hidden = 1; hidden < groups.length; ++hidden) {
            if (neededWidth(collapseOrder.length, hidden) <= availableWidth) {
                return {collapsedLabels: collapseOrder.length, hiddenGroups: hidden};
            }
        }
        return {collapsedLabels: collapseOrder.length, hiddenGroups: groups.length};
    }
    readonly property int collapsedLabels: arrangement.collapsedLabels
    readonly property int hiddenGroups: arrangement.hiddenGroups  // counted from the least important

    readonly property FontMetrics metrics: FontMetrics {
        font: priority.font
    }

    function isHidden(group: int, hidden: int): bool {
        return group >= groups.length - hidden;
    }

    function showsLabel(action: QtObject, collapsed: int): bool {
        const position = collapseOrder.indexOf(action);
        return position >= collapsed;  // -1: never labelled
    }

    function inGroup(action: QtObject): bool {
        return groups.some(members => members.some(member => member.action === action));
    }

    // The overflow menu's button is always there: some actions are only ever in the menu.
    function neededWidth(collapsed: int, hidden: int): real {
        let width = iconButtonWidth;
        for (const action of allActions) {
            const kirigamiAction = action as Kirigami.Action;
            if (kirigamiAction?.visible && !inGroup(action)
                    && !(kirigamiAction.displayHint & Kirigami.DisplayHint.AlwaysHide)) {
                width += spacing + iconButtonWidth;
            }
        }
        for (let group = 0; group < groups.length; ++group) {
            if (isHidden(group, hidden)) {
                continue;
            }
            for (const member of groups[group]) {
                if (member.action.visible) {
                    width += spacing + (showsLabel(member.action, collapsed)
                                        ? labelOverhead + metrics.advanceWidth(member.action.text)
                                        : iconButtonWidth);
                }
            }
        }
        return width;
    }

    function displayHint(action: Kirigami.Action): int {
        const group = groups.findIndex(members => members.some(member => member.action === action));
        if (group < 0) {
            return Kirigami.DisplayHint.NoPreference;
        }
        if (isHidden(group, hiddenGroups)) {
            return Kirigami.DisplayHint.AlwaysHide;
        }
        return showsLabel(action, collapsedLabels) ? Kirigami.DisplayHint.NoPreference
                                                   : Kirigami.DisplayHint.IconOnly;
    }
}
