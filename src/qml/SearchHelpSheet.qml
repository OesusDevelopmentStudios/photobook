// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// What the search field understands: the server's search language, explained with one example each.
Kirigami.Dialog {
    id: sheet

    readonly property list<var> sections: [
        {
            title: KI18n.i18nc("@title:group search help", "Tags"),
            text: KI18n.i18nc("@info search help",
                              "Each word is a tag. You get the photos and videos that have every tag you type. Upper and lower case do not matter."),
            example: "beach kid"
        },
        {
            title: KI18n.i18nc("@title:group search help", "Namespaces"),
            text: KI18n.i18nc("@info search help",
                              "A namespace before a tag says what kind of tag it is: author, character, album, category, rating, meta or one of your server's own. A word without one is a general tag."),
            example: "category:photo character:sample_hero"
        },
        {
            title: KI18n.i18nc("@title:group search help", "Leaving out"),
            text: KI18n.i18nc("@info search help",
                              "A minus sign leaves out what follows it."),
            example: "beach -rating:private"
        },
        {
            title: KI18n.i18nc("@title:group search help", "Either, both, groups"),
            text: KI18n.i18nc("@info search help",
                              "| between tags finds items with either of them, a comma needs both. Parentheses group them; a namespace in front of a group applies to all of it."),
            example: "character:(sample_hero|sample_villain) beach,sunset"
        },
        {
            title: KI18n.i18nc("@title:group search help", "Beginnings"),
            text: KI18n.i18nc("@info search help",
                              "A * at the end of a name matches every tag that starts so. Alone after a namespace it matches any tag of that namespace."),
            example: "summer_* -album:*"
        },
        {
            title: KI18n.i18nc("@title:group search help", "Dates"),
            text: KI18n.i18nc("@info search help",
                              "year (2025), month (2025-07) and date (2025-07-14) match the day a photo or video was taken; two dots give a range."),
            example: "year:2025 month:2025-06..2025-08"
        },
        {
            title: KI18n.i18nc("@title:group search help", "Spaces"),
            text: KI18n.i18nc("@info search help",
                              "A space starts the next tag. Tag names have _ instead of spaces, and a group in parentheses has no spaces in it."),
            example: "album:sample_trip"
        },
        {
            title: KI18n.i18nc("@title:group search help", "Suggestions"),
            text: KI18n.i18nc("@info search help",
                              "While you type, matching tags are suggested. The arrow keys pick one, Tab or Enter take it; Enter on its own searches."),
            example: ""
        },
        {
            title: KI18n.i18nc("@title:group search help", "Hidden and restricted"),
            text: KI18n.i18nc("@info search help",
                              "Your hidden filters (in Settings) leave out what they match, unless your search names one of their tags. Photos and videos with a tag an admin restricted for your account never show."),
            example: ""
        },
        {
            title: KI18n.i18nc("@title:group search help", "In the viewer"),
            text: KI18n.i18nc("@info search help",
                              "A click on a tag in the viewer's tag pane searches for it."),
            example: ""
        }
    ]

    title: KI18n.i18nc("@title:window", "Searching")
    preferredWidth: Kirigami.Units.gridUnit * 30
    padding: Kirigami.Units.largeSpacing
    standardButtons: Kirigami.Dialog.Close

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Repeater {
            model: sheet.sections

            delegate: ColumnLayout {
                id: section

                required property var modelData

                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Heading {
                    Layout.fillWidth: true
                    level: 4
                    text: section.modelData.title
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: section.modelData.text
                    wrapMode: Text.Wrap
                }

                Controls.Label {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: section.modelData.example
                    font: Kirigami.Theme.fixedWidthFont
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
            }
        }
    }
}
