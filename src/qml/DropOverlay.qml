// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// Over the whole window while files are dragged over it: where they can go. The window decides the zones (zonesFor);
// with none it takes no drops, so a page's own drop area (the Upload page's) gets them.
Item {
    id: overlay

    enum Zones {
        None,
        OpenOnly,
        UploadAndOpen
    }

    property int zones: DropOverlay.Zones.None
    readonly property bool dragging: area.containsDrag
    readonly property bool overUpload: zones === DropOverlay.Zones.UploadAndOpen && area.containsDrag
                                       && area.drag.x < width / 2

    signal uploadDropped(list<url> urls)
    signal openDropped(list<url> urls)

    // Connected, on the library (either tab), an album overview or the viewer: both zones; not connected, on Welcome
    // or the viewer: Open alone; in full screen or a slideshow, and on any other page: none.
    // pageKind: "library", "albumOverview", "viewer", "welcome", or anything else
    function zonesFor(pageKind: string, loggedIn: bool, immersive: bool): int {
        if (immersive) {
            return DropOverlay.Zones.None;
        }

        if (loggedIn && ["library", "albumOverview", "viewer"].includes(pageKind)) {
            return DropOverlay.Zones.UploadAndOpen;
        }

        if (!loggedIn && ["welcome", "viewer"].includes(pageKind)) {
            return DropOverlay.Zones.OpenOnly;
        }

        return DropOverlay.Zones.None;
    }

    // x in the overlay: Upload is the left half when it is shown
    function takeDrop(urls: list<url>, x: real) {
        if (zones === DropOverlay.Zones.UploadAndOpen && x < width / 2) {
            uploadDropped(urls);
        } else if (zones !== DropOverlay.Zones.None) {
            openDropped(urls);
        }
    }

    component Zone: Rectangle {
        id: zone

        property string iconName
        property string text
        property bool lit: false

        Layout.fillWidth: true
        Layout.fillHeight: true
        radius: Kirigami.Units.cornerRadius * 2
        color: lit ? Qt.alpha(Kirigami.Theme.highlightColor, 0.25) : "transparent"
        border.width: 2
        border.color: lit ? Kirigami.Theme.highlightColor
                          : Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor,
                                                                     Kirigami.Theme.textColor, 0.3)

        ColumnLayout {
            anchors.centerIn: parent
            spacing: Kirigami.Units.largeSpacing

            Kirigami.Icon {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Kirigami.Units.iconSizes.huge
                Layout.preferredHeight: Kirigami.Units.iconSizes.huge
                source: zone.iconName
            }

            Kirigami.Heading {
                Layout.alignment: Qt.AlignHCenter
                level: 2
                text: zone.text
            }
        }
    }

    DropArea {
        id: area

        objectName: "windowDrop"
        anchors.fill: parent
        enabled: overlay.zones !== DropOverlay.Zones.None
        keys: ["text/uri-list"]
        onDropped: drop => {
            overlay.takeDrop(drop.urls, drop.x);
            drop.accept(Qt.CopyAction);
        }
    }

    Rectangle {
        objectName: "dropZones"
        anchors.fill: parent
        visible: area.containsDrag
        color: Qt.alpha(Kirigami.Theme.backgroundColor, 0.97)  // the page only just shows through

        RowLayout {
            anchors.fill: parent
            anchors.margins: Kirigami.Units.gridUnit * 2
            spacing: Kirigami.Units.gridUnit * 2

            Zone {
                objectName: "uploadZone"
                visible: overlay.zones === DropOverlay.Zones.UploadAndOpen
                iconName: "cloud-upload"
                text: KI18n.i18nc("@label A place to drop files", "Upload to Server")
                lit: overlay.overUpload
            }

            Zone {
                objectName: "openZone"
                iconName: "document-open"
                text: KI18n.i18nc("@label A place to drop files", "Open")
                lit: !overlay.overUpload
            }
        }
    }
}
