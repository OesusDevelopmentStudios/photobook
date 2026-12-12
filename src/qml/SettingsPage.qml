// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// The categories in a sidebar, the chosen one's settings beside it; the window's minimum width keeps both in view.
// Every category's settings stay made while the page is open, only hidden, so nothing typed is lost when another
// category is shown.
Kirigami.Page {
    id: page

    required property Connection connection
    required property HiddenFilterEditor hiddenFilterEditor
    required property LibraryView libraryView
    required property VideoPlayer videoPlayer
    required property Downloader downloader
    required property UpdateCheck updateCheck
    required property string applicationName  // "Photobook", or "Photobook Dev" for the development app

    property string category: "account"

    readonly property list<var> categories: [
        {key: "account", name: KI18n.i18nc("@title Settings category", "Account"), icon: "user-identity"},
        {key: "server", name: KI18n.i18nc("@title Settings category", "Server"), icon: "network-server"},
        {key: "library", name: KI18n.i18nc("@title Settings category", "Library"), icon: "folder-pictures"},
        {key: "viewer", name: KI18n.i18nc("@title Settings category", "Viewer"), icon: "view-preview"},
        {key: "updates", name: KI18n.i18nc("@title Settings category", "Updates"), icon: "update-none"},
    ]

    // What the search finds: each setting's name and some other words for it. target: what is scrolled to.
    readonly property list<var> searchableSettings: [
        {category: "account", target: loggedInField, name: KI18n.i18nc("@item:inlistbox A setting", "Logged in as"),
         keywords: [KI18n.i18nc("@info:search keyword", "user"), KI18n.i18nc("@info:search keyword", "name")]},
        {category: "account", target: logOutButton, name: KI18n.i18nc("@item:inlistbox A setting", "Log Out"),
         keywords: [KI18n.i18nc("@info:search keyword", "sign out"), KI18n.i18nc("@info:search keyword", "logout")]},
        {category: "server", target: serverField, name: KI18n.i18nc("@item:inlistbox A setting", "Server address"),
         keywords: [KI18n.i18nc("@info:search keyword", "URL"), KI18n.i18nc("@info:search keyword", "connection")]},
        {category: "server", target: serverManagementSection,
         name: KI18n.i18nc("@item:inlistbox A setting", "Web admin"),
         keywords: [KI18n.i18nc("@info:search keyword", "accounts"), KI18n.i18nc("@info:search keyword", "namespaces"),
                    KI18n.i18nc("@info:search keyword", "tags"), KI18n.i18nc("@info:search keyword", "jobs"),
                    KI18n.i18nc("@info:search keyword", "management")]},
        {category: "server", target: serverUpdateMessage, shown: connection.serverUpdateVersion.length > 0,
         name: KI18n.i18nc("@item:inlistbox A setting", "Server update"),
         keywords: [KI18n.i18nc("@info:search keyword", "update"), KI18n.i18nc("@info:search keyword", "upgrade"),
                    KI18n.i18nc("@info:search keyword", "new version")]},
        {category: "library", target: tabsField, name: KI18n.i18nc("@item:inlistbox A setting", "Library page tabs"),
         keywords: [KI18n.i18nc("@info:search keyword", "albums"), KI18n.i18nc("@info:search keyword", "sections")]},
        {category: "library", target: hiddenFiltersSection,
         name: KI18n.i18nc("@item:inlistbox A setting", "Hidden filters"),
         keywords: [KI18n.i18nc("@info:search keyword", "hide"), KI18n.i18nc("@info:search keyword", "tags"),
                    KI18n.i18nc("@info:search keyword", "exclude")]},
        {category: "library", target: downloadSection, shown: connection.localLibraryDir.length === 0,
         name: KI18n.i18nc("@item:inlistbox A setting", "Download folder"),
         keywords: [KI18n.i18nc("@info:search keyword", "downloads"), KI18n.i18nc("@info:search keyword", "save")]},
        {category: "viewer", target: startMutedSwitch,
         name: KI18n.i18nc("@item:inlistbox A setting", "Start videos muted"),
         keywords: [KI18n.i18nc("@info:search keyword", "sound"), KI18n.i18nc("@info:search keyword", "volume"),
                    KI18n.i18nc("@info:search keyword", "audio")]},
        {category: "viewer", target: framingField, name: KI18n.i18nc("@item:inlistbox A setting", "Framing"),
         keywords: [KI18n.i18nc("@info:search keyword", "fit"), KI18n.i18nc("@info:search keyword", "fill"),
                    KI18n.i18nc("@info:search keyword", "original size"),
                    KI18n.i18nc("@info:search keyword", "video size")]},
        {category: "updates", target: updateCheckSwitch,
         name: KI18n.i18nc("@item:inlistbox A setting", "Check for new versions"),
         keywords: [KI18n.i18nc("@info:search keyword", "update"), KI18n.i18nc("@info:search keyword", "upgrade"),
                    KI18n.i18nc("@info:search keyword", "release"), KI18n.i18nc("@info:search keyword", "notice")]},
    ]

    signal leaveRequested()  // the window asks first about unsaved filter changes
    signal logOutRequested()
    signal aboutRequested()

    function categoryName(key: string): string {
        return categories.find(category => category.key === key)?.name ?? "";
    }

    // Its category, scrolled to it, and marked for a moment
    function openSetting(setting: var) {
        category = setting.category;
        reveal(setting.target);
    }

    function reveal(target: Item) {
        settingsColumn.ensurePolished();  // the category just shown is laid out now, not at the next frame
        const flickable = categoryArea.contentItem as Flickable;
        const top = target.mapToItem(flickable.contentItem, 0, 0).y;
        flickable.contentY = Math.max(0, Math.min(top - settingsColumn.margin,
                                                  flickable.contentHeight - flickable.height));
        settingMark.target = target;
        settingMark.flash();
    }

    title: KI18n.i18nc("@title", "Settings")
    padding: 0

    Component.onCompleted: hiddenFilterEditor.load()

    onBackRequested: event => {
        if (hiddenFilterEditor.hasChanges) {
            event.accepted = true;  // the page stays until the changes are saved or dropped
            leaveRequested();
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        SettingsSidebar {
            id: sidebar

            Layout.fillHeight: true
            // Room for the search's placeholder also with a wide font: the style's wraps it, and loops on its width.
            Layout.preferredWidth: Kirigami.Units.gridUnit * 13
            categories: page.categories
            settings: page.searchableSettings.filter(setting => setting.shown !== false)
            currentKey: page.category
            onChosen: key => page.category = key
            onSettingChosen: setting => page.openSetting(setting)
            pages: [
                {key: "about", icon: "help-about",
                 name: KI18n.i18nc("@action %1 is the app's name", "About %1", page.applicationName),
                 keywords: [KI18n.i18nc("@info:search keyword", "version"),
                            KI18n.i18nc("@info:search keyword", "credits"),
                            KI18n.i18nc("@info:search keyword", "authors"),
                            KI18n.i18nc("@info:search keyword", "license")]},
            ]
            onPageRequested: page.aboutRequested()
        }

        Kirigami.Separator {
            Layout.fillHeight: true
        }

        Controls.ScrollView {
            id: categoryArea

            objectName: "categoryArea"
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            contentHeight: settingsColumn.implicitHeight + settingsColumn.margin * 2

            // Margins of its own: the style gives the scroll view's content none. Not wider than reads well.
            ColumnLayout {
                id: settingsColumn

                readonly property real margin: Kirigami.Units.largeSpacing * 2

                x: margin
                y: margin
                width: Math.min(categoryArea.availableWidth - margin * 2, Kirigami.Units.gridUnit * 36)
                spacing: Kirigami.Units.largeSpacing

                Kirigami.Heading {
                    objectName: "categoryHeading"
                    Layout.fillWidth: true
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

                    SettingsField {
                        id: loggedInField

                        label: KI18n.i18nc("@label", "Logged in as:")

                        Controls.Label {
                            Layout.fillWidth: true
                            text: page.connection.username
                            elide: Text.ElideRight
                        }
                    }

                    Controls.Button {
                        id: logOutButton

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

                    SettingsField {
                        id: serverField

                        label: KI18n.i18nc("@label", "Server:")

                        Controls.Label {
                            objectName: "serverAddress"
                            Layout.fillWidth: true
                            text: page.connection.serverAddress
                            elide: Text.ElideMiddle
                        }
                    }

                    // From the server's own check; shown here even once its notice is dismissed
                    Kirigami.InlineMessage {
                        id: serverUpdateMessage

                        objectName: "serverUpdate"
                        Layout.fillWidth: true
                        visible: page.connection.serverUpdateVersion.length > 0
                        type: page.connection.serverUpdateSameLine ? Kirigami.MessageType.Information
                                                                   : Kirigami.MessageType.Warning
                        text: page.connection.serverUpdateSameLine
                              ? KI18n.i18nc("@info %1 is a version number",
                                            "photobook-db %1 is available for the server.",
                                            page.connection.serverUpdateVersion)
                              : KI18n.i18nc("@info %1 is a version number",
                                            "photobook-db %1 is available for the server. It starts a new line: "
                                            + "once the server has it, this Photobook needs updating too before it "
                                            + "can connect.", page.connection.serverUpdateVersion)
                        actions: [
                            Kirigami.Action {
                                icon.name: "network-server"
                                text: KI18n.i18nc("@action:button", "Server Management")
                                onTriggered: Qt.openUrlExternally(page.connection.serverUpdatePageUrl)
                            }
                        ]
                    }

                    SettingsSection {
                        id: serverManagementSection

                        title: KI18n.i18nc("@title:group", "Server Management")

                        // Shown to every account: the web admin asks for the admin's password itself.
                        Controls.Label {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: KI18n.i18nc("@info", "Accounts, namespaces, tags and the server's settings are "
                                              + "managed in its web admin. It needs the server's admin account.")
                        }

                        Controls.Button {
                            icon.name: "globe"
                            text: KI18n.i18nc("@action:button", "Open the Web Admin")
                            objectName: "openWebAdmin"
                            onClicked: Qt.openUrlExternally(page.connection.webAdminUrl)
                        }
                    }
                }

                ColumnLayout {
                    objectName: "librarySettings"
                    Layout.fillWidth: true
                    visible: page.category === "library"
                    spacing: Kirigami.Units.largeSpacing

                    SettingsSection {
                        title: KI18n.i18nc("@title:group", "Sections")

                        // One label for both, so that it is not greyed out with the switch that cannot be turned off
                        SettingsField {
                            id: tabsField

                            label: KI18n.i18nc("@label", "Library page tabs:")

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
                    }

                    SettingsSection {
                        id: hiddenFiltersSection

                        title: KI18n.i18nc("@title:group", "Hidden Filters")

                        HiddenFilterSettings {
                            Layout.fillWidth: true
                            editor: page.hiddenFilterEditor
                        }
                    }

                    // Library videos are copied, not downloaded, from a server on this computer.
                    SettingsSection {
                        id: downloadSection

                        objectName: "downloadSettings"
                        visible: page.connection.localLibraryDir.length === 0
                        title: KI18n.i18nc("@title:group", "Downloads")

                        // A download's folder dialog starts here, and a folder chosen there is remembered here too.
                        SettingsField {
                            label: KI18n.i18nc("@label", "Download folder:")

                            RowLayout {
                                Layout.fillWidth: true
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
                }

                ColumnLayout {
                    objectName: "viewerSettings"
                    Layout.fillWidth: true
                    visible: page.category === "viewer"
                    spacing: Kirigami.Units.largeSpacing

                    SettingsSection {
                        title: KI18n.i18nc("@title:group", "Videos")

                        Controls.Switch {
                            id: startMutedSwitch

                            objectName: "startVideosMuted"
                            Layout.fillWidth: true
                            text: KI18n.i18nc("@option:check", "Start videos muted")
                            checked: page.videoPlayer.startMuted
                            onToggled: page.videoPlayer.startMuted = checked
                        }

                        // As the video controls' menu sets it: each video opened starts with it.
                        SettingsField {
                            id: framingField

                            label: KI18n.i18nc("@label How a video fits the view", "Framing:")

                            Controls.ComboBox {
                                objectName: "videoFraming"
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

                ColumnLayout {
                    objectName: "updatesSettings"
                    Layout.fillWidth: true
                    visible: page.category === "updates"
                    spacing: Kirigami.Units.largeSpacing

                    SettingsSection {
                        title: KI18n.i18nc("@title:group", "Photobook")

                        Controls.Switch {
                            id: updateCheckSwitch

                            objectName: "updateCheck"
                            Layout.fillWidth: true
                            text: KI18n.i18nc("@option:check", "Check for new Photobook versions")
                            checked: page.updateCheck.enabled
                            onToggled: page.updateCheck.enabled = checked
                        }
                    }
                }
            }

            // A setting opened from the search: a frame around it for a moment
            Rectangle {
                id: settingMark

                property Item target: null

                function flash() {
                    fade.restart();
                }

                objectName: "settingMark"
                x: target ? target.mapToItem(parent, 0, 0).x - Kirigami.Units.smallSpacing : 0
                y: target ? target.mapToItem(parent, 0, 0).y - Kirigami.Units.smallSpacing : 0
                width: target ? target.width + Kirigami.Units.smallSpacing * 2 : 0
                height: target ? target.height + Kirigami.Units.smallSpacing * 2 : 0
                z: 1
                radius: Kirigami.Units.cornerRadius
                color: Qt.alpha(Kirigami.Theme.highlightColor, 0.15)
                border.color: Kirigami.Theme.highlightColor
                border.width: 2
                opacity: 0

                SequentialAnimation {
                    id: fade

                    PropertyAction {
                        target: settingMark
                        property: "opacity"
                        value: 1
                    }

                    PauseAnimation {
                        duration: 1200
                    }

                    NumberAnimation {
                        target: settingMark
                        property: "opacity"
                        to: 0
                        duration: Kirigami.Units.longDuration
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
