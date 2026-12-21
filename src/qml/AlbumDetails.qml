// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// An album's name, tag and rating, above its tags in the sidebar; fields for them while it is edited
ColumnLayout {
    id: details

    required property AlbumEditor editor

    component Caption: Controls.Label {
        color: Kirigami.Theme.disabledTextColor
    }

    component DetailField: Controls.TextField {
        required property string value
        signal valueTyped(string text)

        Layout.fillWidth: true
        text: value
        enabled: !details.editor.busy
        onTextEdited: valueTyped(text)
        onAccepted: details.editor.save()
    }

    spacing: Kirigami.Units.smallSpacing

    Kirigami.Heading {
        objectName: "albumName"
        Layout.fillWidth: true
        visible: !details.editor.editing
        level: 3
        text: details.editor.albumName
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
    }

    GridLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Kirigami.Units.largeSpacing
        visible: details.editor.canEdit
        columns: 2
        columnSpacing: Kirigami.Units.largeSpacing
        rowSpacing: Kirigami.Units.smallSpacing

        Caption {
            visible: details.editor.editing
            text: KI18n.i18nc("@label:textbox of an album", "Name")
        }

        DetailField {
            objectName: "albumNameField"
            visible: details.editor.editing
            value: details.editor.newName
            onValueTyped: text => details.editor.newName = text
        }

        Caption {
            text: KI18n.i18nc("@label the tag that puts photos in the album", "Tag")
        }

        Controls.Label {
            objectName: "albumTag"
            Layout.fillWidth: true
            visible: !details.editor.editing
            text: details.editor.albumTag
            textFormat: Text.PlainText
            elide: Text.ElideRight
        }

        DetailField {
            objectName: "albumTagField"
            visible: details.editor.editing
            value: details.editor.newTag
            onValueTyped: text => details.editor.newTag = text
        }

        Caption {
            text: KI18n.i18nc("@label who may see the album, e.g. private", "Rating")
        }

        RowLayout {
            visible: !details.editor.editing
            spacing: Kirigami.Units.smallSpacing

            Controls.Label {
                objectName: "albumRating"
                text: details.editor.rating || "–"
            }

            AutomaticMark {
                objectName: "albumRatingAutomatic"
                visible: !details.editor.ratingIsChosen && details.editor.rating.length > 0
            }
        }

        // The first entry leaves it to the album's media.
        Controls.ComboBox {
            id: ratingBox

            function showRating() {
                currentIndex = details.editor.newRating.length > 0
                               ? details.editor.ratings.indexOf(details.editor.newRating) + 1 : 0;
            }

            objectName: "albumRatingBox"
            Layout.fillWidth: true
            visible: details.editor.editing
            enabled: !details.editor.busy
            model: [KI18n.i18nc("@item:inlistbox the rating of the album's strictest photo or video", "Automatic")]
                   .concat(details.editor.ratings)
            onActivated: index => details.editor.newRating = index > 0 ? details.editor.ratings[index - 1] : ""
            onModelChanged: Qt.callLater(showRating)
            Component.onCompleted: showRating()

            Connections {
                target: details.editor

                function onNewDetailsChanged() {
                    ratingBox.showRating();
                }
            }
        }
    }
}
