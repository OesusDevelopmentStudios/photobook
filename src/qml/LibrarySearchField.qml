// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// Long searches wrap and the field grows downwards, up to maximumLines; then it scrolls. The text stays one line of
// search terms: line breaks pasted in become spaces.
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
    property alias text: area.text
    property alias cursorPosition: area.cursorPosition
    readonly property int maximumLines: 5
    readonly property real lineHeight: area.contentHeight / Math.max(area.lineCount, 1)
    property bool settingText: false  // the text is changed here, not typed
    // TextArea also reports a text change when only the cursor moves
    property string lastText: ""

    signal searchRequested(string text)
    signal helpRequested()

    function selectAll() {
        area.selectAll();
    }

    function setText(newText: string, newCursorPosition: int) {
        settingText = true;
        lastText = newText;
        area.text = newText;
        area.cursorPosition = newCursorPosition;
        settingText = false;
    }

    function followTyping() {
        typing = true;
        typedCursorPosition = area.cursorPosition;
        searchSuggestions.setTypedSearch(area.text, area.cursorPosition);
    }

    function closeIfCursorMoved() {
        if (area.cursorPosition !== typedCursorPosition) {
            typing = false;
        }
    }

    function search() {
        typing = false;
        searchRequested(area.text);
    }

    function textEdited() {
        if (area.text === lastText) {
            return;
        }
        lastText = area.text;
        if (/[\r\n\t]/.test(area.text)) {
            setText(area.text.replace(/[\r\n\t]/g, " "), area.cursorPosition);
        }
        followTyping();
        if (area.text.length === 0 && searchedText.length > 0) {
            searchRequested("");
        }
    }

    function moveFocus(forward: bool) {
        const next = area.nextItemInFocusChain(forward);
        if (next) {
            next.forceActiveFocus(forward ? Qt.TabFocusReason : Qt.BacktabFocusReason);
        }
    }

    implicitWidth: Kirigami.Units.gridUnit * 12
    implicitHeight: scrollView.height + Kirigami.Units.smallSpacing + helpLink.implicitHeight

    // A search started elsewhere, e.g. a tag clicked in the viewer, shows here.
    onSearchedTextChanged: {
        if (area.text.trim() !== searchedText) {
            typing = false;
            setText(searchedText, searchedText.length);
        }
    }

    Controls.ScrollView {
        id: scrollView

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: Math.min(area.implicitHeight,
                         field.lineHeight * field.maximumLines + area.topPadding + area.bottomPadding)
        focus: true  // a focus scope itself: passes the field's focus on to the text
        Controls.ScrollBar.horizontal.policy: Controls.ScrollBar.AlwaysOff

        // A frame of its own: the style's is too faint on the sidebar's colour.
        background: Rectangle {
            Kirigami.Theme.colorSet: Kirigami.Theme.View
            Kirigami.Theme.inherit: false
            color: Kirigami.Theme.backgroundColor
            radius: Kirigami.Units.cornerRadius
            border.width: 1
            border.color: area.activeFocus ? Kirigami.Theme.focusColor
                                           : Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor,
                                                                                     Kirigami.Theme.textColor, 0.3)
        }

        Controls.TextArea {
            id: area

            width: scrollView.availableWidth
            focus: true
            wrapMode: TextEdit.Wrap
            textFormat: TextEdit.PlainText
            leftPadding: searchIcon.width + Kirigami.Units.smallSpacing * 3
            rightPadding: clearButton.width + Kirigami.Units.smallSpacing
            placeholderText: KI18n.i18nc("@info:placeholder", "Search tags…")
            inputMethodHints: Qt.ImhNoPredictiveText
            Kirigami.SpellCheck.enabled: false  // tags are not words of a language
            Accessible.name: KI18n.i18nc("@info:accessible", "Search")
            Accessible.searchEdit: true
            background: null  // the scroll view draws the frame

            onTextChanged: {
                if (!field.settingText) {
                    field.textEdited();
                }
            }
            onCursorPositionChanged: field.closeIfCursorMoved()  // typing moves it too, and then follows

            Keys.onPressed: event => {
                switch (event.key) {
                case Qt.Key_Return:
                case Qt.Key_Enter:
                    event.accepted = true;  // never a line break
                    if (field.suggesting && suggestionList.currentIndex >= 0) {
                        field.searchSuggestions.choose(suggestionList.currentIndex);
                    } else if (!(event.modifiers & Qt.ShiftModifier)) {
                        field.search();
                    }
                    return;
                case Qt.Key_Tab:
                    event.accepted = true;  // never a tab character
                    if (field.suggesting) {
                        field.searchSuggestions.choose(Math.max(suggestionList.currentIndex, 0));
                    } else {
                        field.moveFocus(true);
                    }
                    return;
                case Qt.Key_Backtab:
                    event.accepted = true;
                    field.moveFocus(false);
                    return;
                }

                if (!field.suggesting) {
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
                    field.typing = false;
                    break;
                default:
                    return;
                }
                event.accepted = true;
            }
        }
    }

    // Beside the first line, also when the field has grown
    Kirigami.Icon {
        id: searchIcon

        x: Kirigami.Units.smallSpacing * 2
        y: area.topPadding + (field.lineHeight - height) / 2
        implicitWidth: Kirigami.Units.iconSizes.sizeForLabels
        implicitHeight: Kirigami.Units.iconSizes.sizeForLabels
        color: area.placeholderTextColor
        source: "search"
    }

    Controls.ToolButton {
        id: clearButton

        objectName: "clearSearchButton"
        anchors.right: scrollView.right
        y: area.topPadding + (field.lineHeight - height) / 2
        icon.name: field.LayoutMirroring.enabled ? "edit-clear-locationbar-ltr" : "edit-clear-locationbar-rtl"
        icon.width: Kirigami.Units.iconSizes.sizeForLabels
        icon.height: Kirigami.Units.iconSizes.sizeForLabels
        display: Controls.AbstractButton.IconOnly
        text: KI18n.i18nc("@action:button", "Clear search")
        visible: area.text.length > 0
        focusPolicy: Qt.NoFocus
        onClicked: {
            area.clear();
            area.forceActiveFocus();
        }
    }

    // Takes no focus: the field keeps it, and gets it back when the help closes.
    Kirigami.LinkButton {
        id: helpLink

        objectName: "searchHelpButton"
        anchors.right: parent.right
        anchors.top: scrollView.bottom
        anchors.topMargin: Kirigami.Units.smallSpacing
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
        y: Math.min(scrollView.height, area.cursorRectangle.y + area.cursorRectangle.height
                                  - (scrollView.contentItem as Flickable).contentY + Kirigami.Units.smallSpacing)
        width: scrollView.width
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
                required property int mediaCount

                width: ListView.view.width
                highlighted: ListView.isCurrentItem
                onClicked: field.searchSuggestions.choose(index)

                contentItem: RowLayout {
                    spacing: Kirigami.Units.largeSpacing

                    Controls.Label {
                        Layout.fillWidth: true
                        text: suggestion.tag
                        elide: Text.ElideRight
                    }

                    Controls.Label {
                        text: suggestion.mediaCount
                        color: Kirigami.Theme.disabledTextColor
                    }
                }
            }
        }
    }
}
