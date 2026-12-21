// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.ki18n

Controls.TextField {
    id: field

    required property TagRowsEditor editor
    required property string namespaceName
    readonly property TagSuggestions suggestions: editor.suggestions
    // One list per editor, for the field typed in last: only this field's may be chosen.
    readonly property bool offersSuggestions: activeFocus && !dismissed && suggestions.namespaceName === namespaceName
                                              && suggestions.count > 0
    property bool dismissed: false  // Escape closed the list; typing on brings it back

    signal escapePressed(KeyEvent event)  // without suggestions; accept it to keep it from the page

    placeholderText: KI18n.i18nc("@info:placeholder", "Add a tag…")
    enabled: !editor.busy
    onTextChanged: {
        dismissed = false;
        editor.setTypedName(namespaceName, text);
    }
    onAccepted: {
        const row = offersSuggestions ? suggestionList.currentIndex : -1;
        const chosen = row < 0 ? text : suggestions.nameAt(row);
        editor.addTag(namespaceName, chosen);  // once added, the editor empties the field
    }

    // Before any shortcut of the page
    Keys.onShortcutOverride: event => event.accepted = offersSuggestions && event.key === Qt.Key_Escape
    Keys.onEscapePressed: event => {
        event.accepted = offersSuggestions;
        if (offersSuggestions) {
            dismissed = true;
        } else {
            escapePressed(event);
        }
    }
    Keys.onDownPressed: event => {
        event.accepted = offersSuggestions;
        if (offersSuggestions) {
            suggestionList.currentIndex = Math.min(suggestionList.currentIndex + 1, suggestionList.count - 1);
        }
    }
    Keys.onUpPressed: event => {
        event.accepted = offersSuggestions;
        if (offersSuggestions) {
            suggestionList.currentIndex = Math.max(suggestionList.currentIndex - 1, -1);
        }
    }

    // The editor may change the text itself: emptied once added, or when the changes are dropped.
    Connections {
        target: field.editor

        function onTypedNamesChanged() {
            const typed = field.editor.typedName(field.namespaceName);
            if (field.text !== typed) {
                field.text = typed;
            }
        }
    }

    Controls.Popup {
        y: -height  // above: the field may be at the bottom of the window
        width: field.width
        padding: 0
        visible: field.offersSuggestions
        closePolicy: Controls.Popup.NoAutoClose  // shown while there are suggestions

        contentItem: ListView {
            id: suggestionList

            objectName: "tagSuggestionList"

            implicitHeight: contentHeight
            model: field.suggestions
            currentIndex: -1
            onCountChanged: currentIndex = -1  // new suggestions: nothing chosen yet

            delegate: Controls.ItemDelegate {
                id: suggestion

                required property string name
                required property string owner
                required property int mediaCount

                width: ListView.view.width
                highlighted: ListView.isCurrentItem
                onClicked: field.editor.addTag(field.namespaceName, name)

                contentItem: TagSuggestionContent {
                    text: suggestion.name
                    owner: suggestion.owner
                    mediaCount: suggestion.mediaCount
                }
            }
        }
    }
}
