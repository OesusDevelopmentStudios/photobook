// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// The library's search: a SearchBar (long searches wrap and the field grows, up to five lines) with the tags matching
// the word typed, and a link to the search help.
// Enter searches, unless a suggestion is highlighted with the arrow keys: Enter or Tab then takes it; Tab takes the
// first when none is. A suggestion taken only changes the text; the search starts at the next Enter. Moving the
// cursor, Enter and Escape close the list.
FocusScope {
    id: field

    required property SearchSuggestions searchSuggestions
    required property string searchedText  // what the library shows now
    readonly property TagSuggestions suggestions: searchSuggestions.suggestions
    // The popup stays visible while it closes, so this says whether it is meant to show.
    readonly property bool suggesting: activeFocus && typing && suggestions.count > 0
    property bool typing: false
    property int typedCursorPosition: -1
    property alias text: bar.text
    property alias cursorPosition: bar.cursorPosition
    property alias helpText: helpLink.text
    property bool offersHelp: true  // the link to the search help under the field

    signal searchRequested(string text)
    signal helpRequested()

    function selectAll() {
        bar.selectAll();
    }

    function setText(newText: string, newCursorPosition: int) {
        bar.setText(newText, newCursorPosition);
    }

    function followTyping() {
        typing = true;
        typedCursorPosition = bar.cursorPosition;
        searchSuggestions.setTypedSearch(bar.text, bar.cursorPosition);
    }

    // What the grid shows, also over text typed without searching it
    function showSearchedText() {
        typing = false;
        setText(searchedText, searchedText.length);
    }

    function search() {
        typing = false;
        searchRequested(bar.text);
    }

    // The suggestions' keys; the bar does the rest (Enter searches, Tab moves on).
    function takeKey(event: KeyEvent) {
        switch (event.key) {
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if (suggesting && suggestionList.currentIndex >= 0) {
                event.accepted = true;
                searchSuggestions.choose(suggestionList.currentIndex);
            }
            return;
        case Qt.Key_Tab:
            if (suggesting) {
                event.accepted = true;
                searchSuggestions.choose(Math.max(suggestionList.currentIndex, 0));
            }
            return;
        }

        if (!suggesting) {
            return;
        }

        switch (event.key) {
        case Qt.Key_Down:
            suggestionList.currentIndex = Math.min(suggestionList.currentIndex + 1, suggestionList.count - 1);
            break;
        case Qt.Key_Up:
            suggestionList.currentIndex = Math.max(suggestionList.currentIndex - 1, -1);
            break;
        case Qt.Key_Escape:
            typing = false;
            break;
        default:
            return;
        }
        event.accepted = true;
    }

    implicitWidth: bar.implicitWidth
    implicitHeight: bar.height + (offersHelp ? Kirigami.Units.smallSpacing + helpLink.implicitHeight : 0)

    // A search started elsewhere, e.g. a tag clicked in the viewer, shows here.
    onSearchedTextChanged: {
        if (bar.text.trim() !== searchedText) {
            showSearchedText();
        }
    }

    // Typing moves the cursor too, and then follows.
    onCursorPositionChanged: {
        if (bar.cursorPosition !== typedCursorPosition) {
            typing = false;
        }
    }

    SearchBar {
        id: bar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        focus: true
        placeholderText: KI18n.i18nc("@info:placeholder", "Search tags…")
        takesEscape: field.suggesting
        onTextEdited: {
            field.followTyping();
            if (bar.text.length === 0 && field.searchedText.length > 0) {
                field.searchRequested("");
            }
        }
        onAccepted: field.search()
        onKeyPressed: event => field.takeKey(event)
    }

    // Takes no focus: the field keeps it, and gets it back when the help closes.
    Kirigami.LinkButton {
        id: helpLink

        objectName: "searchHelpButton"
        anchors.right: parent.right
        anchors.top: bar.bottom
        anchors.topMargin: Kirigami.Units.smallSpacing
        visible: field.offersHelp
        text: KI18n.i18nc("@action:button", "Search help")
        onClicked: field.helpRequested()
    }

    Connections {
        target: field.searchSuggestions

        function onCompleted(text: string, cursorPosition: int) {
            field.typing = false;
            field.setText(text, cursorPosition);
            field.typedCursorPosition = cursorPosition;
        }
    }

    Controls.Popup {
        id: suggestionPopup

        objectName: "searchSuggestionPopup"
        // Under the line being typed in, but never below the text
        y: Math.min(bar.height, bar.cursorLineBottom + Kirigami.Units.smallSpacing)
        width: bar.width
        padding: 0
        visible: field.suggesting
        closePolicy: Controls.Popup.NoAutoClose  // shown while there are suggestions
        onVisibleChanged: suggestionList.currentIndex = -1

        contentItem: ListView {
            id: suggestionList

            objectName: "searchSuggestionList"
            implicitHeight: contentHeight
            model: field.suggestions
            currentIndex: -1
            onCountChanged: currentIndex = -1  // new suggestions: nothing chosen yet

            delegate: Controls.ItemDelegate {
                id: suggestion

                required property int index
                required property string tag  // with its namespace: the search may need it
                required property string owner
                required property int mediaCount

                width: ListView.view.width
                highlighted: ListView.isCurrentItem
                onClicked: field.searchSuggestions.choose(index)

                contentItem: TagSuggestionContent {
                    text: suggestion.tag
                    owner: suggestion.owner
                    mediaCount: suggestion.mediaCount
                }
            }
        }
    }
}
