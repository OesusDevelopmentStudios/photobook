// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 400
    height: 400

    ListModel {
        id: suggestions
    }

    TestCase {
        name: "TagSuggestionContent"
        when: windowShown

        Component {
            id: listComponent

            ListView {
                width: 210
                height: 400
                model: suggestions

                delegate: Controls.ItemDelegate {
                    id: suggestion

                    required property string name
                    required property string owner
                    required property int mediaCount

                    width: ListView.view.width

                    contentItem: TagSuggestionContent {
                        text: suggestion.name
                        owner: suggestion.owner
                        mediaCount: suggestion.mediaCount
                    }
                }
            }
        }

        function shownList(entries: var): ListView {
            suggestions.clear();
            entries.forEach(entry => suggestions.append(entry));
            const list = createTemporaryObject(listComponent, root);
            tryVerify(() => list.itemAtIndex(entries.length - 1) !== null);
            waitForRendering(list);
            return list;
        }

        function test_showsWholeNamesWhereThereIsRoom() {
            const names = ["sketch", "sea", "solo", "stockholm", "small_garden", "shotgun", "sunglasses", "i", "w"];
            const list = shownList(names.map((name, row) => ({name: name, owner: "", mediaCount: 801 >> row})));

            for (let row = 0; row < names.length; ++row) {
                const label = findChild(list.itemAtIndex(row), "suggestionName");
                verify(!label.truncated, names[row] + " is cut off at " + label.width + " of " + label.implicitWidth);
            }
        }

        function test_aLongNameGivesWayToItsOwnerAndCount() {
            const list = shownList([{name: "a_very_long_name_that_cannot_fit_here@studio", owner: "studio", mediaCount: 12}]);
            const row = list.itemAtIndex(0);
            const count = findChild(row, "suggestionCount");

            verify(findChild(row, "suggestionName").truncated);
            verify(!findChild(row, "suggestionOwner").truncated);
            verify(count.mapToItem(row, count.width, 0).x <= row.width);
        }
    }
}
