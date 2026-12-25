// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami

// The footer is inside the zone: as a sibling on top it would take the hover, hide, give it back, and flicker.
Item {
    id: zone

    required property Viewer viewer
    required property TagEditor tagEditor
    property TagPaneLayout tagPaneLayout: null
    property bool pinned: false
    property bool held: false  // shown without the pointer, e.g. while a menu of the controls is open
    property real availableHeight: 0
    property Component controls: null
    readonly property MediaDetailsFooter footer: detailsFooter
    readonly property Item controlsBar: controlsLoader.item as Item
    readonly property real contentHeight: detailsFooter.implicitHeight + controlsLoader.height  // also while hidden

    height: contentHeight + Kirigami.Units.gridUnit * 2

    HoverHandler {
        id: hover
    }

    Loader {
        id: controlsLoader

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: detailsFooter.top
        sourceComponent: zone.controls
        visible: detailsFooter.visible
        opacity: detailsFooter.opacity
        transform: Translate {
            y: (1 - detailsFooter.reveal) * (controlsLoader.height + detailsFooter.height)
        }
    }

    MediaDetailsFooter {
        id: detailsFooter

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        viewer: zone.viewer
        tagEditor: zone.tagEditor
        tagPaneLayout: zone.tagPaneLayout
        shown: hover.hovered || expanded || zone.pinned || zone.held
        availableHeight: zone.availableHeight
    }
}
