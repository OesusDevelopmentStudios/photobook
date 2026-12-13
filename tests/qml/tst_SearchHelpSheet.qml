// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls
import QtTest
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 800
    height: 600

    TextField {
        id: searchField
    }

    SearchHelpSheet {
        id: sheet
    }

    TestCase {
        name: "SearchHelpSheet"
        when: windowShown

        function init() {
            searchField.forceActiveFocus();
        }

        function queries(): list<string> {
            const found = [];
            for (const section of sheet.sections) {
                for (const example of section.examples) {
                    found.push(example.query);
                }
            }
            return found;
        }

        function test_explainsEachPartOfTheSearchLanguage() {
            const titles = sheet.sections.map(section => section.title);

            for (const part of ["Tags", "Leaving out", "Kinds of tags", "Either", "Starts with", "Dates", "Owners",
                                "Groups"]) {
                verify(titles.includes(part), part);
            }
        }

        // The examples are what the search field takes, letter for letter.
        function test_examplesUseTheSearchSyntax() {
            const examples = queries().join(" ");

            for (const syntax of ["category:photo", "-rating:private", "(hero|villain)", "beach,sunset",
                                  "summer_*", "month:2025-06..2025-08", "hero@sample_studio"]) {
                verify(examples.includes(syntax), syntax);
            }
        }

        // Each rule has an example, and each example says what it finds.
        function test_saysWhatEachExampleFinds() {
            for (const section of sheet.sections) {
                verify(section.examples.length > 0, section.title);
                for (const example of section.examples) {
                    verify(example.meaning.length > 0, example.query);
                }
            }
        }

        // Shown as typed: in a frame like the search field's, beside what it finds
        function test_showsEachExampleAsTyped() {
            sheet.open();
            tryCompare(sheet, "opened", true);

            for (const query of queries()) {
                verify(findLabel(sheet.contentItem, query) !== null, query);
            }
            sheet.close();
            tryCompare(sheet, "visible", false);
        }

        function findLabel(item: Item, text: string): Item {
            if (item.text === text) {
                return item;
            }
            for (const child of item.children) {
                const found = findLabel(child, text);
                if (found !== null) {
                    return found;
                }
            }
            return null;
        }

        function test_escapeClosesItAndTheFieldGetsTheFocusBack() {
            sheet.open();
            tryCompare(sheet, "opened", true);
            verify(!searchField.activeFocus, "the sheet has it while open");

            keyClick(Qt.Key_Escape);

            tryCompare(sheet, "visible", false);
            verify(searchField.activeFocus);
        }
    }
}
