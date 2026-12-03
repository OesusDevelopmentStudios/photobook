// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// The categories in a sidebar, the chosen one's settings beside it. In a narrow window the list fills the page and a
// category opens instead of it; Back returns to the list. Every category's settings stay made while the page is open,
// only hidden, so nothing typed is lost when another category is shown.
Kirigami.Page {
    id: page

    required property Connection connection
    required property HiddenFilterEditor hiddenFilterEditor
    required property LibraryView libraryView
    required property VideoPlayer videoPlayer
    required property Downloader downloader

    property string category: "account"
    readonly property bool narrow: width < Kirigami.Units.gridUnit * 30
    property bool categoryOpen: false  // in a narrow window: the category shown instead of the list

    readonly property list<var> categories: [
        {key: "account", name: KI18n.i18nc("@title Settings category", "Account"), icon: "user-identity"},
        {key: "server", name: KI18n.i18nc("@title Settings category", "Server"), icon: "network-server"},
        {key: "library", name: KI18n.i18nc("@title Settings category", "Library"), icon: "folder-pictures"},
        {key: "viewer", name: KI18n.i18nc("@title Settings category", "Viewer"), icon: "view-preview"},
    ]

    signal leaveRequested()  // the window asks first about unsaved filter changes
    signal logOutRequested()

    function categoryName(key: string): string {
        return categories.find(category => category.key === key)?.name ?? "";
    }

    function openCategory(key: string) {
        category = key;
        categoryOpen = true;
    }

    title: narrow && categoryOpen ? categoryName(category) : KI18n.i18nc("@title", "Settings")
    padding: 0

    Component.onCompleted: hiddenFilterEditor.load()

    onBackRequested: event => {
        if (narrow && categoryOpen) {
            event.accepted = true;  // back to the list; unsaved filter changes stay
            categoryOpen = false;
        } else if (hiddenFilterEditor.hasChanges) {
            event.accepted = true;  // the page stays until the changes are saved or dropped
            leaveRequested();
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        SettingsSidebar {
            Layout.fillHeight: true
            Layout.fillWidth: page.narrow
            Layout.preferredWidth: Kirigami.Units.gridUnit * 12
            visible: !page.narrow || !page.categoryOpen
            categories: page.categories
            currentKey: page.category
            showsCurrent: !page.narrow
            onChosen: key => page.openCategory(key)
        }

        Kirigami.Separator {
            Layout.fillHeight: true
            visible: !page.narrow
        }

        Controls.ScrollView {
            id: categoryArea

            objectName: "categoryArea"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !page.narrow || page.categoryOpen
            contentWidth: availableWidth
            contentHeight: settingsColumn.implicitHeight + settingsColumn.margin * 2

            // Margins of its own: the style gives the scroll view's content none.
            ColumnLayout {
                id: settingsColumn

                readonly property real margin: Kirigami.Units.largeSpacing * 2

                x: margin
                y: margin
                width: categoryArea.availableWidth - margin * 2
                spacing: Kirigami.Units.largeSpacing

                // In a narrow window the page's title says it.
                Kirigami.Heading {
                    objectName: "categoryHeading"
                    visible: !page.narrow
                    text: page.categoryName(page.category)
                }

                ColumnLayout {
                    objectName: "accountSettings"
                    Layout.fillWidth: true
                    visible: page.category === "account"
                    spacing: Kirigami.Units.largeSpacing

                    Kirigami.InlineMessage {
                        Layout.fillWidth: true
                        visible: page.connection.keyringWarning.length > 0
                        type: Kirigami.MessageType.Warning
                        text: page.connection.keyringWarning
                    }

                    Kirigami.FormLayout {
                        Layout.fillWidth: true

                        Controls.Label {
                            Kirigami.FormData.label: KI18n.i18nc("@label", "Logged in as:")
                            text: page.connection.username
                        }
                    }

                    // Outside the form, so that it sits in the middle rather than in the form's field column.
                    Controls.Button {
                        Layout.alignment: Qt.AlignHCenter
                        icon.name: "system-log-out"
                        text: KI18n.i18nc("@action:button", "Log Out")
                        objectName: "logOut"
                        onClicked: page.logOutRequested()
                    }
                }

                ColumnLayout {
                    objectName: "serverSettings"
                    Layout.fillWidth: true
                    visible: page.category === "server"
                    spacing: Kirigami.Units.largeSpacing

                    // One form per category: twinned forms fail to part when the page goes.
                    Kirigami.FormLayout {
                        Layout.fillWidth: true

                        Controls.Label {
                            objectName: "serverAddress"
                            Kirigami.FormData.label: KI18n.i18nc("@label", "Server:")
                            text: page.connection.serverAddress
                        }

                        Kirigami.Separator {
                            Kirigami.FormData.isSection: true
                            Kirigami.FormData.label: KI18n.i18nc("@title:group", "Server Management")
                        }
                    }

                    // Shown to every account: the web admin asks for the admin's password itself.
                    Controls.Label {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.maximumWidth: Kirigami.Units.gridUnit * 25
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: KI18n.i18nc("@info", "Accounts, namespaces, tags and imports are managed in the server's "
                                          + "web admin. It needs the server's admin account.")
                    }

                    Controls.Button {
                        Layout.alignment: Qt.AlignHCenter
                        icon.name: "globe"
                        text: KI18n.i18nc("@action:button", "Open the Web Admin")
                        objectName: "openWebAdmin"
                        onClicked: Qt.openUrlExternally(page.connection.webAdminUrl)
                    }
                }

                ColumnLayout {
                    objectName: "librarySettings"
                    Layout.fillWidth: true
                    visible: page.category === "library"
                    spacing: Kirigami.Units.largeSpacing

                    Kirigami.FormLayout {
                        Layout.fillWidth: true

                        Kirigami.Separator {
                            Kirigami.FormData.isSection: true
                            Kirigami.FormData.label: KI18n.i18nc("@title:group", "Sections")
                        }

                        // One label for both, so that it is not greyed out with the switch that cannot be turned off
                        ColumnLayout {
                            Kirigami.FormData.label: KI18n.i18nc("@label", "Library page tabs:")
                            Kirigami.FormData.labelAlignment: Qt.AlignTop
                            spacing: Kirigami.Units.smallSpacing

                            Controls.Switch {
                                objectName: "showLibraryTab"
                                text: KI18n.i18nc("@option:check The tab with the grid of photos and videos", "Library")
                                checked: page.libraryView.libraryTabShown
                                enabled: !checked || page.libraryView.albumsTabShown
                                onToggled: page.libraryView.libraryTabShown = checked
                            }

                            Controls.Switch {
                                objectName: "showAlbumsTab"
                                text: KI18n.i18nc("@option:check The tab with the albums", "Albums")
                                checked: page.libraryView.albumsTabShown
                                enabled: !checked || page.libraryView.libraryTabShown
                                onToggled: page.libraryView.albumsTabShown = checked
                            }
                        }

                        Kirigami.Separator {
                            Kirigami.FormData.isSection: true
                            Kirigami.FormData.label: KI18n.i18nc("@title:group", "Hidden Filters")
                        }

                        HiddenFilterSettings {
                            Layout.fillWidth: true
                            editor: page.hiddenFilterEditor
                        }

                        Kirigami.Separator {
                            Kirigami.FormData.isSection: true
                            Kirigami.FormData.label: KI18n.i18nc("@title:group", "Downloads")
                        }

                        // A download's folder dialog starts here, and a folder chosen there is remembered here too.
                        RowLayout {
                            Layout.fillWidth: true
                            Kirigami.FormData.label: KI18n.i18nc("@label", "Download folder:")
                            spacing: Kirigami.Units.smallSpacing

                            Controls.Label {
                                objectName: "downloadFolder"
                                Layout.fillWidth: true
                                text: page.downloader.folderPath
                                elide: Text.ElideMiddle
                            }

                            Controls.Button {
                                objectName: "chooseDownloadFolder"
                                icon.name: "folder-open"
                                text: KI18n.i18nc("@action:button", "Choose…")
                                onClicked: {
                                    downloadFolderDialog.currentFolder = page.downloader.folder;
                                    downloadFolderDialog.open();
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    objectName: "viewerSettings"
                    Layout.fillWidth: true
                    visible: page.category === "viewer"
                    spacing: Kirigami.Units.largeSpacing

                    Kirigami.FormLayout {
                        Layout.fillWidth: true

                        Kirigami.Separator {
                            Kirigami.FormData.isSection: true
                            Kirigami.FormData.label: KI18n.i18nc("@title:group", "Videos")
                        }

                        Controls.Switch {
                            objectName: "startVideosMuted"
                            text: KI18n.i18nc("@option:check", "Start videos muted")
                            checked: page.videoPlayer.startMuted
                            onToggled: page.videoPlayer.startMuted = checked
                        }

                        // As the video controls' menu sets it: each video opened starts with it.
                        Controls.ComboBox {
                            objectName: "videoFraming"
                            Kirigami.FormData.label: KI18n.i18nc("@label How a video fits the view", "Framing:")
                            textRole: "text"
                            valueRole: "fit"
                            model: [
                                {text: KI18n.i18nc("@item:inlistbox One video pixel per screen pixel", "Original Size"),
                                 fit: VideoPlayer.VideoFit.ActualSize},
                                {text: KI18n.i18nc("@item:inlistbox The whole video, with bars where needed", "Fit"),
                                 fit: VideoPlayer.VideoFit.Fit},
                                {text: KI18n.i18nc("@item:inlistbox No bars, the edges cut off", "Fill"),
                                 fit: VideoPlayer.VideoFit.Fill},
                            ]
                            onActivated: page.videoPlayer.fit = currentValue
                            // Once the model is in: indexOfValue() does not follow it.
                            Component.onCompleted: currentIndex = Qt.binding(() => indexOfValue(page.videoPlayer.fit))
                        }
                    }
                }
            }
        }
    }

    FolderDialog {
        id: downloadFolderDialog

        title: KI18n.i18nc("@title:window", "Choose the Download Folder")
        onAccepted: page.downloader.folder = selectedFolder
    }
}
