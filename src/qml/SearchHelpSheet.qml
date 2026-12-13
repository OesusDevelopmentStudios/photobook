// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// The search language, from the everyday to the rarer: each rule in a sentence, and examples as they are typed into
// the search field, each beside what it finds. Then a few things good to know.
Kirigami.Dialog {
    id: sheet

    readonly property list<var> sections: [
        {
            title: KI18n.i18nc("@title:group search help", "Tags"),
            text: KI18n.i18nc("@info search help", "Type tags to find what has all of them."),
            examples: [
                {query: "beach", meaning: KI18n.i18nc("@info search help example", "Everything tagged beach")},
                {query: "beach sunset", meaning: KI18n.i18nc("@info search help example", "Tagged beach and sunset")}
            ]
        },
        {
            title: KI18n.i18nc("@title:group search help", "Leaving out"),
            text: KI18n.i18nc("@info search help", "A minus leaves out what follows it."),
            examples: [
                {query: "beach -rating:private",
                 meaning: KI18n.i18nc("@info search help example", "Beach, but nothing private")}
            ]
        },
        {
            title: KI18n.i18nc("@title:group search help", "Kinds of tags"),
            text: KI18n.i18nc("@info search help",
                              "A kind before a tag says what it is about: author, character, album, category, rating, copyright, meta, or one your server adds. A tag without one is general."),
            examples: [
                {query: "character:sample_hero",
                 meaning: KI18n.i18nc("@info search help example", "Everything sample_hero is in")},
                {query: "author:sample_artist",
                 meaning: KI18n.i18nc("@info search help example", "Made by sample_artist")},
                {query: "category:photo", meaning: KI18n.i18nc("@info search help example", "Photos only")}
            ]
        },
        {
            title: KI18n.i18nc("@title:group search help", "Either"),
            text: KI18n.i18nc("@info search help", "A | between tags finds either."),
            examples: [
                {query: "beach|lake", meaning: KI18n.i18nc("@info search help example", "Beach, lake, or both")},
                {query: "character:(hero|villain)",
                 meaning: KI18n.i18nc("@info search help example", "Either character: the kind is for the whole group")}
            ]
        },
        {
            title: KI18n.i18nc("@title:group search help", "Starts with"),
            text: KI18n.i18nc("@info search help", "A * at the end matches every tag that starts so."),
            examples: [
                {query: "summer_*", meaning: KI18n.i18nc("@info search help example", "summer_trip, summer_2025, …")},
                {query: "-album:*", meaning: KI18n.i18nc("@info search help example", "In no album yet")}
            ]
        },
        {
            title: KI18n.i18nc("@title:group search help", "Dates"),
            text: KI18n.i18nc("@info search help", "The day a photo or video was taken. Two dots give a range."),
            examples: [
                {query: "year:2025", meaning: KI18n.i18nc("@info search help example", "Taken in 2025")},
                {query: "month:2025-06..2025-08",
                 meaning: KI18n.i18nc("@info search help example", "Taken from June to August 2025")},
                {query: "date:2025-07-14", meaning: KI18n.i18nc("@info search help example", "Taken on 14 July 2025")}
            ]
        },
        {
            title: KI18n.i18nc("@title:group search help", "Owners"),
            text: KI18n.i18nc("@info search help",
                              "Some tags belong to an owner, shown as hero (sample_studio). An @ picks that owner's."),
            examples: [
                {query: "character:hero@sample_studio",
                 meaning: KI18n.i18nc("@info search help example", "Only sample_studio's hero")},
                {query: "copyright:sample_studio",
                 meaning: KI18n.i18nc("@info search help example", "Everything of sample_studio's")}
            ]
        },
        {
            title: KI18n.i18nc("@title:group search help", "Groups"),
            text: KI18n.i18nc("@info search help",
                              "A comma needs both. A space starts the next tag, so names use _ and groups have no spaces."),
            examples: [
                {query: "(beach,sunset)|lake",
                 meaning: KI18n.i18nc("@info search help example", "A beach at sunset, or a lake")},
                {query: "album:sample_trip",
                 meaning: KI18n.i18nc("@info search help example", "The album “sample trip”")}
            ]
        }
    ]

    readonly property list<string> tips: [
        KI18n.i18nc("@info search help",
                    "While you type, matching tags are suggested. The arrow keys pick one, Tab or Enter takes it."),
        KI18n.i18nc("@info search help", "A click on a tag in the viewer searches for it."),
        KI18n.i18nc("@info search help", "A tab's filter is added to every search in that tab."),
        KI18n.i18nc("@info search help", "Tags an admin restricted for you never show.")
    ]

    title: KI18n.i18nc("@title:window", "Searching")
    preferredWidth: Kirigami.Units.gridUnit * 34
    padding: Kirigami.Units.largeSpacing
    standardButtons: Kirigami.Dialog.Close

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing * 2

        Repeater {
            model: sheet.sections

            delegate: ColumnLayout {
                id: section

                required property var modelData

                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Heading {
                    Layout.fillWidth: true
                    level: 2
                    text: section.modelData.title
                }

                Controls.Label {
                    Layout.fillWidth: true
                    Layout.bottomMargin: Kirigami.Units.smallSpacing
                    text: section.modelData.text
                    wrapMode: Text.Wrap
                }

                Repeater {
                    model: section.modelData.examples

                    delegate: RowLayout {
                        id: example

                        required property var modelData

                        Layout.fillWidth: true
                        spacing: Kirigami.Units.largeSpacing

                        // As typed into the search field
                        FieldFrame {
                            focused: false
                            Layout.preferredWidth: Kirigami.Units.gridUnit * 15
                            Layout.alignment: Qt.AlignTop
                            implicitHeight: query.implicitHeight + Kirigami.Units.smallSpacing * 2

                            Kirigami.Icon {
                                id: searchIcon

                                anchors.left: parent.left
                                anchors.leftMargin: Kirigami.Units.smallSpacing * 2
                                anchors.verticalCenter: parent.verticalCenter
                                implicitWidth: Kirigami.Units.iconSizes.sizeForLabels
                                implicitHeight: Kirigami.Units.iconSizes.sizeForLabels
                                source: "search"
                                color: Kirigami.Theme.disabledTextColor
                            }

                            Controls.Label {
                                id: query

                                anchors.left: searchIcon.right
                                anchors.right: parent.right
                                anchors.leftMargin: Kirigami.Units.smallSpacing * 2
                                anchors.rightMargin: Kirigami.Units.smallSpacing * 2
                                anchors.verticalCenter: parent.verticalCenter
                                text: example.modelData.query
                                font: Kirigami.Theme.fixedWidthFont
                                wrapMode: Text.WrapAnywhere
                                textFormat: Text.PlainText
                            }
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignVCenter
                            text: example.modelData.meaning
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Heading {
                Layout.fillWidth: true
                level: 2
                text: KI18n.i18nc("@title:group search help", "Good to know")
            }

            Repeater {
                model: sheet.tips

                delegate: Controls.Label {
                    required property string modelData

                    Layout.fillWidth: true
                    text: "• " + modelData
                    wrapMode: Text.Wrap
                }
            }
        }
    }
}
