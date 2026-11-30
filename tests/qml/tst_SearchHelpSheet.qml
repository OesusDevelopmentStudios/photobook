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

        function test_explainsEachPartOfTheSearchLanguage() {
            const titles = sheet.sections.map(section => section.title);

            for (const part of ["Namespaces", "Leaving out", "Either, both, groups", "Beginnings", "Dates"]) {
                verify(titles.includes(part), part);
            }
        }

        // The examples are what the search field takes, letter for letter.
        function test_examplesUseTheSearchSyntax() {
            const examples = sheet.sections.map(section => section.example).join(" ");

            for (const syntax of ["category:photo", "-rating:private", "(sample_hero|sample_villain)", "beach,sunset",
                                  "summer_*", "month:2025-06..2025-08"]) {
                verify(examples.includes(syntax), syntax);
            }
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
