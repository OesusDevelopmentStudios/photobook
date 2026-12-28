// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

Rectangle {
    id: footer

    required property Viewer viewer
    required property TagEditor tagEditor
    property TagPaneLayout tagPaneLayout: null
    property bool shown: false
    property bool expanded: false
    property real availableHeight: Kirigami.Units.gridUnit * 25
    readonly property real maximumDetailsHeight: availableHeight * 0.4

    readonly property string summary: {
        const parts = [];
        if (!isNaN(viewer.takenAt.getTime())) {
            parts.push(viewer.takenAt.toLocaleDateString(Qt.locale(), Locale.ShortFormat));
        }
        if (viewer.mediaDisplaySize.width > 0) {  // 0 until a local video has loaded
            parts.push(KI18n.i18nc("@info %1 × %2 is a size in pixels", "%1 × %2",
                                   viewer.mediaDisplaySize.width, viewer.mediaDisplaySize.height));
        }
        if (viewer.fileSize > 0) {
            parts.push(Qt.locale().formattedDataSize(viewer.fileSize));
        }
        return parts.join(" · ");
    }

    // 0 hidden, 1 shown; in between while sliding
    property real reveal: shown ? 1 : 0

    function dateAndTime(moment: date): string {
        return KI18n.i18nc("@info %1 is a date, %2 a time", "%1 %2",
                           moment.toLocaleDateString(Qt.locale(), Locale.LongFormat),
                           moment.toLocaleTimeString(Qt.locale(), Locale.ShortFormat));
    }

    function takenAtText(): string {
        switch (viewer.takenAtSource) {
        case Viewer.TakenAtSource.Taken:
            return KI18n.i18nc("@info %1 is a date and time; when the photo or video was taken", "%1 (taken at)",
                               dateAndTime(viewer.takenAt));
        case Viewer.TakenAtSource.FileDate:
            return KI18n.i18nc("@info %1 is a date and time; the file's modification time", "%1 (file date)",
                               dateAndTime(viewer.takenAt));
        case Viewer.TakenAtSource.ImportTime:
            return KI18n.i18nc("@info %1 is a date and time; when it came into the library", "%1 (import date)",
                               dateAndTime(viewer.takenAt));
        }
        return KI18n.i18nc("@info The date a photo or video was taken", "Unknown");
    }

    implicitHeight: content.implicitHeight + Kirigami.Units.smallSpacing * 2
    visible: reveal > 0
    opacity: reveal
    transform: Translate {
        y: (1 - footer.reveal) * footer.height
    }
    color: Qt.alpha(Kirigami.Theme.backgroundColor, 0.85)

    Behavior on reveal {
        NumberAnimation {
            duration: Kirigami.Units.shortDuration
            easing.type: Easing.OutCubic
        }
    }

    // Keeps clicks, drags and the wheel on the footer from reaching the photo or video underneath.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: wheel => wheel.accepted = true
    }

    ColumnLayout {
        id: content

        anchors.fill: parent
        anchors.leftMargin: Kirigami.Units.largeSpacing
        anchors.rightMargin: Kirigami.Units.largeSpacing
        anchors.topMargin: Kirigami.Units.smallSpacing
        anchors.bottomMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing

        RowLayout {
            id: headerRow

            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing

            IconButton {
                objectName: "tagPaneToggle"
                visible: footer.tagPaneLayout !== null && footer.tagEditor.canEdit
                enabled: !footer.tagEditor.editing  // the tags are edited in the pane
                icon.name: "tag"
                text: KI18n.i18nc("@action:button", "Show Tags")
                checkable: true
                checked: footer.tagPaneLayout?.open ?? false
                onToggled: footer.tagPaneLayout.open = checked
            }

            Controls.Label {
                Layout.fillWidth: true
                text: footer.viewer.fileName
                textFormat: Text.PlainText
                elide: Text.ElideMiddle  // keeps the file's extension in view
                font.bold: true
            }

            Controls.Label {
                text: footer.summary
            }

            IconButton {
                icon.name: footer.expanded ? "arrow-down" : "arrow-up"
                text: footer.expanded ? KI18n.i18nc("@action:button", "Hide Details")
                                      : KI18n.i18nc("@action:button", "Show Details")
                onClicked: footer.expanded = !footer.expanded
            }
        }

        Loader {
            Layout.fillWidth: true
            active: footer.expanded
            visible: active
            sourceComponent: detailsComponent
        }
    }

    component DetailRow: RowLayout {
        id: row

        property string label
        default property alias content: valueArea.data

        spacing: Kirigami.Units.largeSpacing

        Controls.Label {
            Layout.preferredWidth: Kirigami.Units.gridUnit * 7
            Layout.alignment: Qt.AlignTop
            horizontalAlignment: Text.AlignRight
            verticalAlignment: Text.AlignVCenter
            text: row.label
            color: Kirigami.Theme.disabledTextColor
            elide: Text.ElideRight
        }

        ColumnLayout {
            id: valueArea

            Layout.fillWidth: true
        }
    }

    Component {
        id: detailsComponent

        Controls.ScrollView {
            id: detailsScroll

            implicitHeight: Math.min(details.implicitHeight, footer.maximumDetailsHeight)
            contentWidth: availableWidth

            ColumnLayout {
                id: details

                width: detailsScroll.availableWidth
                spacing: Kirigami.Units.smallSpacing

                DetailRow {
                    Layout.fillWidth: true
                    label: KI18n.i18nc("@label The date a photo or video was taken", "Taken:")

                    Controls.Label {
                        Layout.fillWidth: true
                        text: footer.takenAtText()
                        wrapMode: Text.Wrap
                    }
                }

                DetailRow {
                    objectName: "cameraRow"
                    Layout.fillWidth: true
                    visible: footer.viewer.camera.length > 0
                    label: KI18n.i18nc("@label What took the photo, maker and model", "Camera:")

                    Controls.Label {
                        Layout.fillWidth: true
                        text: footer.viewer.camera
                        textFormat: Text.PlainText  // the file's words
                        wrapMode: Text.Wrap
                    }
                }

                DetailRow {
                    objectName: "softwareRow"
                    Layout.fillWidth: true
                    visible: footer.viewer.software.length > 0
                    label: KI18n.i18nc("@label The program that wrote the file", "Software:")

                    Controls.Label {
                        Layout.fillWidth: true
                        text: footer.viewer.software
                        textFormat: Text.PlainText  // the file's words
                        wrapMode: Text.Wrap
                    }
                }

                DetailRow {
                    Layout.fillWidth: true
                    visible: footer.viewer.fromLibrary
                    label: KI18n.i18nc("@label The date a photo or video came into the library", "Imported:")

                    Controls.Label {
                        Layout.fillWidth: true
                        text: footer.dateAndTime(footer.viewer.importedAt)
                        wrapMode: Text.Wrap
                    }
                }

                DetailRow {
                    Layout.fillWidth: true
                    label: KI18n.i18nc("@label A file's MIME type", "Type:")

                    Controls.Label {
                        Layout.fillWidth: true
                        text: footer.viewer.mimeType
                    }
                }

                DetailRow {
                    Layout.fillWidth: true
                    label: footer.viewer.fromLibrary
                           ? KI18n.i18nc("@label A path in the server's library", "In the library:")
                           : KI18n.i18nc("@label", "Folder:")

                    // Selectable, so the place can be copied
                    Kirigami.SelectableLabel {
                        Layout.fillWidth: true
                        text: footer.viewer.location
                        textFormat: TextEdit.PlainText
                        wrapMode: Text.WrapAnywhere
                    }
                }
            }
        }
    }
}
