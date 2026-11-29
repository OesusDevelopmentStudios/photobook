// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick

// Plays exactly while the slideshow does, even if paused before it began, so Space moves both the same way.
QtObject {
    id: link

    required property Slideshow slideshow
    property bool showsVideo: false

    readonly property bool videoMayPlay: !slideshow.running || !slideshow.paused

    signal playRequested
    signal pauseRequested

    function follow(): void {
        if (link.slideshow.running && link.showsVideo) {
            link.slideshow.paused ? link.pauseRequested() : link.playRequested();
        }
    }

    readonly property Connections slideshowState: Connections {
        target: link.slideshow

        function onStateChanged(): void {
            link.follow();
        }
    }
}
