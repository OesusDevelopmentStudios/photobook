// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// Playing and seeking are only requested: the viewer drives Qt's MediaPlayer.
Rectangle {
    id: controls

    required property VideoPlayer videoPlayer
    property bool playing: false
    property real position: 0  // milliseconds
    property real duration: 0
    property bool seekable: false
    property bool fullScreen: false
    property bool fullScreenButtonShown: true
    property bool floating: false  // over the video, e.g. in full screen: rounded and more see-through

    // A menu of these controls lies outside them: whoever hides the controls on leaving keeps them while it is open.
    readonly property bool menuOpen: speedMenu.visible || fitMenu.visible

    signal playPauseRequested
    signal seekRequested(real position)
    signal fullScreenRequested(bool fullScreen)

    readonly property bool previewing: videoPlayer.hasPreviews && duration > 0 && (scrubHover.hovered || scrubBar.pressed)
    readonly property real previewX: scrubBar.pressed ? scrubBar.leftPadding + scrubBar.visualPosition * scrubBar.availableWidth
                                                      : scrubHover.point.position.x
    readonly property real previewPosition: Math.max(0, Math.min(1, (previewX - scrubBar.leftPadding)
                                                                      / scrubBar.availableWidth)) * duration

    function speedText(speed: real): string {
        return KI18n.i18nc("@action:button %1 is a playback speed, e.g. 1.5", "%1×",
                           speed.toLocaleString(Qt.locale(), "g", 3));
    }

    implicitHeight: row.implicitHeight + Kirigami.Units.smallSpacing * 2
    color: Qt.alpha(Kirigami.Theme.backgroundColor, floating ? 0.7 : 0.85)
    radius: floating ? Kirigami.Units.cornerRadius : 0

    Rectangle {
        objectName: "scrubPreview"
        visible: controls.previewing
        width: previewFrame.width + Kirigami.Units.smallSpacing * 2
        height: previewFrame.height + previewTime.implicitHeight + Kirigami.Units.smallSpacing * 3
        x: Math.max(0, Math.min(controls.width - width, scrubBar.mapToItem(controls, controls.previewX, 0).x - width / 2))
        y: -height - Kirigami.Units.smallSpacing
        radius: Kirigami.Units.cornerRadius
        color: Kirigami.Theme.backgroundColor
        border.color: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.2)

        Item {
            id: previewFrame

            x: Kirigami.Units.smallSpacing
            y: Kirigami.Units.smallSpacing
            width: controls.videoPlayer.previewFrameSize.width
            height: controls.videoPlayer.previewFrameSize.height
            clip: true

            Image {
                readonly property point offset: controls.videoPlayer.previewFrameOffset(controls.previewPosition)

                objectName: "previewSprite"
                x: -offset.x
                y: -offset.y
                source: controls.videoPlayer.previewSprite
                // A local video's sprite is made on the GUI thread, so it is requested there.
                asynchronous: false
            }
        }

        Controls.Label {
            id: previewTime

            objectName: "previewTime"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: previewFrame.bottom
            anchors.topMargin: Kirigami.Units.smallSpacing
            text: controls.videoPlayer.timeText(controls.previewPosition)
            font.features: {"tnum": 1}
        }
    }

    RowLayout {
        id: row

        anchors.fill: parent
        anchors.leftMargin: Kirigami.Units.smallSpacing
        anchors.rightMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing

        Controls.ToolButton {
            objectName: "playPauseButton"
            icon.name: controls.playing ? "media-playback-pause" : "media-playback-start"
            text: controls.playing ? KI18n.i18nc("@action:button", "Pause") : KI18n.i18nc("@action:button", "Play")
            display: Controls.AbstractButton.IconOnly
            Controls.ToolTip.text: text
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
            onClicked: controls.playPauseRequested()
        }

        Controls.Label {
            objectName: "positionLabel"
            text: controls.videoPlayer.timeText(scrubBar.pressed ? scrubBar.value : controls.position)
            font.features: {"tnum": 1}  // the width stays while the numbers change
        }

        Controls.Slider {
            id: scrubBar

            objectName: "scrubBar"
            Layout.fillWidth: true
            from: 0
            to: Math.max(controls.duration, 1)
            enabled: controls.seekable && controls.duration > 0
            Accessible.name: KI18n.i18nc("@label:slider", "Position in the video")
            onMoved: controls.seekRequested(value)

            HoverHandler {
                id: scrubHover
            }

            Binding on value {
                when: !scrubBar.pressed
                value: controls.position
            }
        }

        Controls.Label {
            objectName: "durationLabel"
            text: controls.videoPlayer.timeText(controls.duration)
            font.features: {"tnum": 1}
        }

        Controls.ToolButton {
            objectName: "speedButton"
            text: controls.speedText(controls.videoPlayer.speed)
            Controls.ToolTip.text: KI18n.i18nc("@info:tooltip", "Playback speed")
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
            onClicked: speedMenu.popup(this, 0, -speedMenu.implicitHeight)

            Controls.Menu {
                id: speedMenu

                objectName: "speedMenu"

                Repeater {
                    model: controls.videoPlayer.speeds

                    Controls.MenuItem {
                        required property real modelData

                        text: controls.speedText(modelData)
                        checkable: true
                        checked: modelData === controls.videoPlayer.speed
                        onTriggered: controls.videoPlayer.speed = modelData
                    }
                }
            }
        }

        Controls.ToolButton {
            objectName: "muteButton"
            readonly property bool silent: controls.videoPlayer.muted || controls.videoPlayer.volume === 0

            icon.name: silent ? "audio-volume-muted" : "audio-volume-high"
            text: controls.videoPlayer.muted ? KI18n.i18nc("@action:button", "Unmute")
                                             : KI18n.i18nc("@action:button", "Mute")
            display: Controls.AbstractButton.IconOnly
            Controls.ToolTip.text: text
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
            onClicked: controls.videoPlayer.muted = !controls.videoPlayer.muted
        }

        Controls.Slider {
            objectName: "volumeSlider"
            Layout.preferredWidth: Kirigami.Units.gridUnit * 5
            from: 0
            to: 1
            value: controls.videoPlayer.volume
            Accessible.name: KI18n.i18nc("@label:slider", "Volume")
            onMoved: {
                controls.videoPlayer.volume = value;
                if (value > 0) {
                    controls.videoPlayer.muted = false;  // turning it up means to hear it
                }
            }
        }

        Controls.ToolButton {
            objectName: "fitButton"

            icon.name: "configure"
            text: KI18n.i18nc("@action:button How the video fits the view", "Framing")
            display: Controls.AbstractButton.IconOnly
            Controls.ToolTip.text: text
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
            onClicked: fitMenu.popup(this, 0, -fitMenu.implicitHeight)

            Controls.Menu {
                id: fitMenu

                objectName: "fitMenu"

                Controls.MenuItem {
                    text: KI18n.i18nc("@action:inmenu One video pixel per screen pixel", "Original Size")
                    checkable: true
                    checked: controls.videoPlayer.fit === VideoPlayer.VideoFit.ActualSize
                    onTriggered: controls.videoPlayer.fit = VideoPlayer.VideoFit.ActualSize
                }

                Controls.MenuItem {
                    text: KI18n.i18nc("@action:inmenu The whole video, with bars where needed", "Fit")
                    checkable: true
                    checked: controls.videoPlayer.fit === VideoPlayer.VideoFit.Fit
                    onTriggered: controls.videoPlayer.fit = VideoPlayer.VideoFit.Fit
                }

                Controls.MenuItem {
                    text: KI18n.i18nc("@action:inmenu No bars, the edges cut off", "Fill")
                    checkable: true
                    checked: controls.videoPlayer.fit === VideoPlayer.VideoFit.Fill
                    onTriggered: controls.videoPlayer.fit = VideoPlayer.VideoFit.Fill
                }
            }
        }

        Controls.ToolButton {
            objectName: "fullScreenButton"

            visible: controls.fullScreenButtonShown
            icon.name: controls.fullScreen ? "view-restore" : "view-fullscreen"
            text: controls.fullScreen ? KI18n.i18nc("@action:button", "Exit Full Screen")
                                      : KI18n.i18nc("@action:button", "Full Screen")
            display: Controls.AbstractButton.IconOnly
            Controls.ToolTip.text: KI18n.i18nc("@info:tooltip %1 is what the button does", "%1 (F11)", text)
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
            onClicked: controls.fullScreenRequested(!controls.fullScreen)
        }
    }
}
