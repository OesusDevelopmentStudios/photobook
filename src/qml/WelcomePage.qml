// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

Kirigami.Page {
    id: page

    required property Connection connection
    property string iconName  // the release app's or Photobook Dev's

    signal openFileRequested()
    signal openFolderRequested()
    signal serverPageRequested()
    signal localServerRequested()
    signal libraryRequested()

    readonly property bool loggedIn: connection.state === Connection.State.LoggedIn

    title: KI18n.i18nc("@title", "Welcome")
    padding: 0
    // No top bar: it would only say "Welcome". It comes for a running upload or download, whose status the window
    // adds to every page's actions.
    globalToolBarStyle: actions.some(action => action.visible) ? Kirigami.ApplicationHeaderStyle.ToolBar
                                                               : Kirigami.ApplicationHeaderStyle.None

    Controls.ScrollView {
        id: scrollView
        anchors.fill: parent
        contentWidth: availableWidth

        Item {
            width: scrollView.availableWidth
            implicitHeight: content.implicitHeight + Kirigami.Units.gridUnit * 2  // what it scrolls by
            height: Math.max(scrollView.availableHeight, implicitHeight)

            ColumnLayout {
                id: content
                anchors.centerIn: parent
                width: Math.min(parent.width - Kirigami.Units.gridUnit * 4, Kirigami.Units.gridUnit * 24)
                spacing: Kirigami.Units.largeSpacing

                Kirigami.Icon {
                    Layout.alignment: Qt.AlignHCenter
                    implicitWidth: Kirigami.Units.iconSizes.enormous
                    implicitHeight: Kirigami.Units.iconSizes.enormous
                    source: page.iconName
                }

                Kirigami.Heading {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: KI18n.i18nc("@title", "Welcome to Photobook")
                }

                Controls.Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    visible: page.loggedIn || page.connection.state === Connection.State.Offline
                             || page.connection.state === Connection.State.ServerUnusable
                    text: page.loggedIn
                        ? KI18n.i18nc("@info %1 is a user name, %2 a server address", "Logged in as %1 on %2.",
                                      page.connection.username, page.connection.serverAddress)
                        : page.connection.state === Connection.State.ServerUnusable
                            ? page.connection.errorMessage
                            : KI18n.i18nc("@info %1 is a server address", "%1 does not answer right now.",
                                          page.connection.serverAddress)
                    textFormat: Text.PlainText
                }

                Item {
                    Layout.preferredHeight: Kirigami.Units.largeSpacing
                }

                Controls.Button {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 14
                    icon.name: "document-open"
                    text: KI18n.i18nc("@action:button", "Open File…")
                    onClicked: page.openFileRequested()
                }

                Controls.Button {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 14
                    icon.name: "folder-open"
                    text: KI18n.i18nc("@action:button", "Open Folder…")
                    onClicked: page.openFolderRequested()
                }

                Controls.Button {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 14
                    icon.name: page.loggedIn ? "view-preview" : "network-server"
                    text: page.loggedIn ? KI18n.i18nc("@action:button", "Library")
                                        : KI18n.i18nc("@action:button", "Use a Remote Server…")
                    onClicked: page.loggedIn ? page.libraryRequested() : page.serverPageRequested()
                }

                Controls.Button {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 14
                    visible: !page.loggedIn
                    icon.name: "computer"
                    text: KI18n.i18nc("@action:button", "Use a Local Server…")
                    onClicked: page.localServerRequested()
                }
            }
        }
    }
}
