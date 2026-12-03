// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// The app's search and filter field: a frame that shows on a sidebar's colour, a search icon and a clear button.
// Long text wraps and the field grows downwards, up to maximumLines; then it scrolls. The text stays one line:
// line breaks and tabs pasted in become spaces. Enter never adds a line: accepted() (not with Shift); Tab moves the
// focus on. A field built on it gets each key first (keyPressed) and accepts the ones it handles itself.
FocusScope {
    id: bar

    property alias text: area.text
    property alias cursorPosition: area.cursorPosition
    property alias placeholderText: area.placeholderText
    property int maximumLines: 5
    readonly property real lineHeight: area.contentHeight / Math.max(area.lineCount, 1)
    // The bottom of the cursor's line, as shown: for a popup under the line being typed
    readonly property real cursorLineBottom: area.cursorRectangle.y + area.cursorRectangle.height
                                             - (scrollView.contentItem as Flickable).contentY
    property bool settingText: false  // the text is changed here, not typed
    // TextArea also reports a text change when only the cursor moves
    property string lastText: ""

    signal textEdited()  // typed, pasted or cleared; not setText()
    signal accepted()
    signal keyPressed(KeyEvent event)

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

    function takeEdit() {
        if (area.text === lastText) {
            return;
        }
        lastText = area.text;
        if (/[\r\n\t]/.test(area.text)) {
            setText(area.text.replace(/[\r\n\t]/g, " "), area.cursorPosition);
        }
        textEdited();
    }

    function moveFocus(forward: bool) {
        const next = area.nextItemInFocusChain(forward);
        if (next) {
            next.forceActiveFocus(forward ? Qt.TabFocusReason : Qt.BacktabFocusReason);
        }
    }

    implicitWidth: Kirigami.Units.gridUnit * 12
    implicitHeight: scrollView.height

    Controls.ScrollView {
        id: scrollView

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: Math.min(area.implicitHeight, bar.lineHeight * bar.maximumLines + area.topPadding + area.bottomPadding)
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
            inputMethodHints: Qt.ImhNoPredictiveText
            Kirigami.SpellCheck.enabled: false  // tags and names are not words of a language
            Accessible.name: KI18n.i18nc("@info:accessible", "Search")
            Accessible.searchEdit: true
            background: null  // the scroll view draws the frame

            onTextChanged: {
                if (!bar.settingText) {
                    bar.takeEdit();
                }
            }

            Keys.onPressed: event => {
                bar.keyPressed(event);
                if (event.accepted) {
                    return;
                }

                switch (event.key) {
                case Qt.Key_Return:
                case Qt.Key_Enter:
                    event.accepted = true;  // never a line break
                    if (!(event.modifiers & Qt.ShiftModifier)) {
                        bar.accepted();
                    }
                    return;
                case Qt.Key_Tab:
                    event.accepted = true;  // never a tab character
                    bar.moveFocus(true);
                    return;
                case Qt.Key_Backtab:
                    event.accepted = true;
                    bar.moveFocus(false);
                    return;
                }
            }
        }
    }

    // Beside the first line, also when the field has grown
    Kirigami.Icon {
        id: searchIcon

        x: Kirigami.Units.smallSpacing * 2
        y: area.topPadding + (bar.lineHeight - height) / 2
        implicitWidth: Kirigami.Units.iconSizes.sizeForLabels
        implicitHeight: Kirigami.Units.iconSizes.sizeForLabels
        color: area.placeholderTextColor
        source: "search"
    }

    Controls.ToolButton {
        id: clearButton

        objectName: "clearSearchButton"
        anchors.right: scrollView.right
        y: area.topPadding + (bar.lineHeight - height) / 2
        icon.name: bar.LayoutMirroring.enabled ? "edit-clear-locationbar-ltr" : "edit-clear-locationbar-rtl"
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
}
