// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The server suggests "character:sample_hero" (3 images) for whatever is typed.
Item {
    id: root

    width: 400
    height: 400

    TestCase {
        id: testCase

        name: "LibrarySearchField"
        when: windowShown

        Component {
            id: fieldComponent

            LibrarySearchField {
                width: 300
                searchSuggestions: TestServices.searchSuggestions
                searchedText: ""
            }
        }

        Component {
            id: spyComponent

            SignalSpy {
                signalName: "searchRequested"
            }
        }

        function initTestCase() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
        }

        // A field with focus, and a spy on the searches it asks for
        function focusedField(): list<QtObject> {
            const field = createTemporaryObject(fieldComponent, root);
            const searches = createTemporaryObject(spyComponent, root, {target: field});
            field.forceActiveFocus();
            return [field, searches];
        }

        function type(text: string) {
            for (const character of text) {
                keyClick(character);
            }
        }

        // Typed, and the suggestion shown
        function typeWithSuggestion(field: LibrarySearchField, text: string) {
            type(text);
            compare(field.text, text);
            tryVerify(() => field.suggesting && field.suggestions.tagAt(0) === "character:sample_hero");
        }

        function test_suggestsForTheTagBeingTyped() {
            const [field] = focusedField();

            typeWithSuggestion(field, "category:photo her");
        }

        function test_enterSearchesWhatIsTyped() {
            const [field, searches] = focusedField();
            typeWithSuggestion(field, "her");

            keyClick(Qt.Key_Return);

            compare(searches.count, 1);
            compare(searches.signalArguments[0][0], "her");
            verify(!field.suggesting);
        }

        function test_tabTakesTheFirstSuggestion() {
            const [field, searches] = focusedField();
            typeWithSuggestion(field, "category:photo her");

            keyClick(Qt.Key_Tab);

            compare(field.text, "category:photo character:sample_hero ");
            compare(field.cursorPosition, field.text.length);
            verify(field.activeFocus, "the focus stays for the next term");
            verify(!field.suggesting);
            compare(searches.count, 0, "taken, not searched yet");
        }

        function test_enterTakesTheHighlightedOneThenSearches() {
            const [field, searches] = focusedField();
            typeWithSuggestion(field, "her");

            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Return);

            compare(field.text, "character:sample_hero ");
            compare(searches.count, 0);

            keyClick(Qt.Key_Return);

            compare(searches.count, 1);
            compare(searches.signalArguments[0][0], "character:sample_hero ");
        }

        function test_aClickTakesASuggestion() {
            const [field] = focusedField();
            typeWithSuggestion(field, "her");
            const list = findChild(field, "searchSuggestionList");
            tryVerify(() => list.itemAtIndex(0) !== null);

            mouseClick(list.itemAtIndex(0));

            compare(field.text, "character:sample_hero ");
        }

        function test_escapeClosesTheListUntilTypingGoesOn() {
            const [field] = focusedField();
            typeWithSuggestion(field, "her");

            keyClick(Qt.Key_Escape);

            verify(!field.suggesting);
            compare(field.text, "her");

            type("o");

            tryCompare(field, "suggesting", true);
        }

        // e.g. a tag clicked in the viewer's tag pane
        function test_showsASearchStartedElsewhere() {
            const [field, searches] = focusedField();

            field.searchedText = "author:sample_artist";

            compare(field.text, "author:sample_artist");
            verify(!field.suggesting);
            compare(searches.count, 0, "already searched");
        }

        // Long enough to wrap in the 300 px field
        function longSearch(terms: int): string {
            const words = [];
            for (let i = 0; i < terms; ++i) {
                words.push("general:beach_" + i);
            }
            return words.join(" ");
        }

        function test_growsDownwardsForALongSearch() {
            const [field] = focusedField();
            const oneLine = field.height;

            type(longSearch(4));

            verify(field.height > oneLine, "taller than one line: " + field.height);
        }

        function test_growsUpToFiveLinesThenScrolls() {
            const [field] = focusedField();
            field.text = longSearch(12);
            const fiveLines = field.height;

            field.text = longSearch(40);

            compare(field.height, fiveLines);
            verify(field.text.length > 0);
        }

        function test_enterAddsNoLineBreak() {
            const [field, searches] = focusedField();
            type("beach");
            keyClick(Qt.Key_Escape);

            keyClick(Qt.Key_Return);

            compare(field.text, "beach");
            compare(searches.count, 1);
        }

        function test_shiftEnterNeitherSearchesNorBreaksTheLine() {
            const [field, searches] = focusedField();
            type("beach");
            keyClick(Qt.Key_Escape);

            keyClick(Qt.Key_Return, Qt.ShiftModifier);

            compare(field.text, "beach");
            compare(searches.count, 0);
        }

        // e.g. pasted from a list of tags
        function test_lineBreaksBecomeSpaces() {
            const [field] = focusedField();

            field.text = "beach\nkid\tsummer";

            compare(field.text, "beach kid summer");
        }

        function test_tabWithoutSuggestionsAddsNoTab() {
            const [field] = focusedField();
            type("beach");
            keyClick(Qt.Key_Escape);

            keyClick(Qt.Key_Tab);

            compare(field.text, "beach");
        }

        function test_theListOpensUnderTheLineBeingTyped() {
            const [field] = focusedField();
            const popup = findChild(field, "searchSuggestionPopup");
            typeWithSuggestion(field, "her");
            const underFirstLine = popup.y;

            field.text = longSearch(4) + " he";
            field.cursorPosition = field.text.length;
            type("r");
            tryVerify(() => field.suggesting);

            verify(popup.y > underFirstLine, popup.y + " should be below " + underFirstLine);
            verify(popup.y <= field.height);
        }

        function test_clearingShowsEverythingAgain() {
            const [field, searches] = focusedField();
            field.searchedText = "beach";
            const clear = findChild(field, "clearSearchButton");
            tryVerify(() => clear.visible);

            mouseClick(clear);

            compare(field.text, "");
            compare(searches.count, 1);
            compare(searches.signalArguments[0][0], "");
            verify(field.activeFocus);
        }

        function test_theHelpButtonAsksForHelpAndLeavesTheFocus() {
            const [field] = focusedField();
            const help = createTemporaryObject(spyComponent, root, {target: field, signalName: "helpRequested"});

            mouseClick(findChild(field, "searchHelpButton"));

            compare(help.count, 1);
            verify(field.activeFocus);
        }

        function test_theHelpLinkStaysUnderTheText() {
            const [field] = focusedField();
            const link = findChild(field, "searchHelpButton");
            const underOneLine = link.y;

            field.text = longSearch(4);

            verify(link.y > underOneLine, link.y + " should be below " + underOneLine);
            compare(link.y + link.height, field.height);
        }

        function test_movingTheCursorClosesTheList() {
            const [field] = focusedField();
            typeWithSuggestion(field, "her");

            keyClick(Qt.Key_Left);

            tryCompare(field, "suggesting", false);
        }
    }
}
