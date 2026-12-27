// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtMultimedia
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.ki18n

Kirigami.Page {
    id: page

    required property Viewer viewer
    required property ViewTransform viewTransform
    required property Navigator navigator
    required property Variants variants
    required property Slideshow slideshow
    required property Connection connection
    required property TagEditor tagEditor
    required property TagPaneLayout tagPaneLayout
    required property SidebarWidth tagPaneWidth
    required property Uploader uploader
    required property MediaActions mediaActions
    required property VideoPlayer videoPlayer

    signal serverPageRequested()
    signal libraryRequested()
    signal tagSearchRequested(string text)
    signal albumOverviewRequested(string albumName)  // from the tag pane, for the item shown
    signal newAlbumRequested(string typedName)  // from the tag pane's album field, for tagEditor
    signal uploadMediaRequested()
    signal uploadFolderRequested()
    signal copyRequested()
    signal shareRequested(string target)
    signal downloadRequested()
    signal deleteRequested()  // the window asks first
    signal trashRequested()
    signal openFolderRequested()
    signal saveRotationRequested()
    signal leaveRequested()  // the window asks first about unsaved tag changes

    onBackRequested: event => {
        if (tagEditor.hasChanges) {
            event.accepted = true;  // the page stays until the changes are saved or dropped
            leaveRequested();
        }
    }

    readonly property bool presenting: slideshow.running
    // A video alone, full screen without a slideshow
    property bool videoFullScreen: false
    // Only the media on screen: the window goes full screen and loses its header
    readonly property bool immersive: presenting || videoFullScreen
    readonly property bool showsVideo: viewer.video
    readonly property bool showsLocalVideo: showsVideo && !viewer.fromLibrary
    // To copy or share. A library video only from a server on this computer: from another one it is downloaded instead.
    readonly property bool fileObtainable: viewer.hasMedia
                                           && (!showsVideo || !viewer.fromLibrary
                                               || connection.localLibraryDir.length > 0)
    // A file opened at the start, with nothing to go back to: Home leads to the library instead, while connected.
    readonly property bool showsHome: Kirigami.ColumnView.index === 0 && !viewer.fromLibrary
                                      && connection.state === Connection.State.LoggedIn
    // Stepping on would lose unsaved tag changes.
    readonly property bool canStep: !tagEditor.hasChanges

    onShowsVideoChanged: {
        if (!showsVideo) {
            videoFullScreen = false;  // stepped to a photo
        }
    }
    onPresentingChanged: {
        if (presenting) {
            videoFullScreen = false;  // the slideshow takes over the screen
        }
    }

    readonly property bool hasOtherMedia: navigator.canGoToNext || navigator.canGoToPrevious
    readonly property bool canStartSlideshow: canStep && viewer.hasMedia && hasOtherMedia

    // Only the position: a long file name would push the controls around; the name is in the footer and title.
    title: navigator.currentIndex < 0 || navigator.mediaCount < 1
           ? ""
           : KI18n.i18nc("@title %1 is the item's position among the items, %2 their number", "%1 of %2",
                         navigator.currentIndex + 1, navigator.mediaCount)
    padding: 0

    background: Rectangle {
        color: page.immersive ? "black" : Kirigami.Theme.backgroundColor
    }

    // Previous and Next stand here rather than among the toolbar's actions, which take more or less room from item to
    // item: they stay under the pointer while stepping. The position between them and the line keep Previous apart from
    // Back, which looks the same.
    titleDelegate: RowLayout {
        id: titleRow

        readonly property bool showsSteps: page.hasOtherMedia && !page.immersive
        readonly property real positionMargin: Kirigami.Units.mediumSpacing - spacing  // to either step
        readonly property bool behindAButton: homeButton.visible || page.Kirigami.ColumnView.index > 0

        Layout.fillWidth: true
        // The buttons always; only the position gives way.
        Layout.minimumWidth: (homeButton.visible ? homeButton.implicitWidth + spacing : 0)
                             + (stepsSeparator.visible ? stepsSeparator.implicitWidth + 3 * spacing : 0)
                             + (showsSteps ? previousButton.implicitWidth + nextButton.implicitWidth + 2 * spacing
                                              + 2 * positionMargin : 0)
        Layout.maximumWidth: implicitWidth
        spacing: Kirigami.Units.smallSpacing

        IconButton {
            id: homeButton

            objectName: "homeButton"
            visible: page.showsHome && !page.immersive
            icon.name: "go-home"
            text: KI18n.i18nc("@action:button", "Library")
            onClicked: page.libraryRequested()

            Controls.ToolTip.text: KI18n.i18nc("@info:tooltip", "Go to the library")
        }

        Kirigami.Separator {
            id: stepsSeparator

            objectName: "stepsSeparator"
            visible: titleRow.showsSteps && titleRow.behindAButton
            Layout.fillHeight: true
            Layout.leftMargin: titleRow.spacing
            Layout.rightMargin: titleRow.spacing
        }

        IconButton {
            id: previousButton

            objectName: "previousButton"
            visible: titleRow.showsSteps
            icon.name: previousAction.icon.name
            text: previousAction.text
            enabled: previousAction.enabled
            onClicked: previousAction.trigger()
        }

        Kirigami.Heading {
            objectName: "pageTitle"
            visible: !page.immersive
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            // Kirigami's distance from the edge, when no button is before it
            Layout.leftMargin: titleRow.showsSteps ? titleRow.positionMargin
                               : !titleRow.behindAButton ? Kirigami.Units.gridUnit - Kirigami.Units.mediumSpacing : 0
            Layout.rightMargin: titleRow.showsSteps ? titleRow.positionMargin : 0
            font.features: {"tnum": 1}  // digits of one width: Next moves only when the number gets one more
            text: page.title
            maximumLineCount: 1
            elide: Text.ElideRight
            textFormat: Text.PlainText
        }

        IconButton {
            id: nextButton

            objectName: "nextButton"
            visible: titleRow.showsSteps
            icon.name: nextAction.icon.name
            text: nextAction.text
            enabled: nextAction.enabled
            onClicked: nextAction.trigger()
        }
    }

    // Hidden: what the item shown can never do. Disabled: what it cannot do right now, e.g. step on from the last one,
    // so that the buttons stay where they are.
    actions: [
        // Library media play in the library's order, so there is no order to choose.
        Kirigami.Action {
            id: librarySlideshowAction

            icon.name: "media-playback-start"
            text: KI18n.i18nc("@action:intoolbar", "Slideshow")
            displayHint: toolbarPriority.displayHint(librarySlideshowAction)
            visible: page.navigator.browsingLibrary && page.viewer.hasMedia && page.hasOtherMedia
            enabled: page.canStartSlideshow
            onTriggered: page.slideshow.start(page.slideshow.order)
        },
        Kirigami.Action {
            id: folderSlideshowAction

            icon.name: "media-playback-start"
            text: KI18n.i18nc("@action:intoolbar", "Slideshow")
            displayHint: toolbarPriority.displayHint(folderSlideshowAction)
            visible: !page.navigator.browsingLibrary && page.viewer.hasMedia && page.hasOtherMedia
            enabled: page.canStartSlideshow

            Kirigami.Action {
                text: KI18n.i18nc("@action:inmenu Slideshow order", "By Name")
                checkable: true
                checked: page.slideshow.order === Slideshow.Order.ByName
                Controls.ActionGroup.group: slideshowOrderGroup
                onTriggered: page.slideshow.start(Slideshow.Order.ByName)
            }
            Kirigami.Action {
                text: KI18n.i18nc("@action:inmenu Slideshow order", "By Date Taken")
                checkable: true
                checked: page.slideshow.order === Slideshow.Order.ByDate
                Controls.ActionGroup.group: slideshowOrderGroup
                onTriggered: page.slideshow.start(Slideshow.Order.ByDate)
            }
            Kirigami.Action {
                text: KI18n.i18nc("@action:inmenu Slideshow order", "In Random Order")
                checkable: true
                checked: page.slideshow.order === Slideshow.Order.Random
                Controls.ActionGroup.group: slideshowOrderGroup
                onTriggered: page.slideshow.start(Slideshow.Order.Random)
            }
        },
        Kirigami.Action {
            id: zoomOutAction

            icon.name: "zoom-out"
            text: KI18n.i18nc("@action:intoolbar", "Zoom Out")
            displayHint: toolbarPriority.displayHint(zoomOutAction)
            shortcut: StandardKey.ZoomOut
            visible: page.viewer.hasMedia
            enabled: page.isCurrentPage && page.viewTransform.canZoomOut
            onTriggered: page.zoomAroundCenter(() => page.viewTransform.zoomOut())
        },
        Kirigami.Action {
            id: zoomInAction

            icon.name: "zoom-in"
            text: KI18n.i18nc("@action:intoolbar", "Zoom In")
            displayHint: toolbarPriority.displayHint(zoomInAction)
            shortcut: StandardKey.ZoomIn
            visible: page.viewer.hasMedia
            enabled: page.isCurrentPage && page.viewTransform.canZoomIn
            onTriggered: page.zoomAroundCenter(() => page.viewTransform.zoomIn())
        },
        // One button to the user: Actual Size while the photo fits the window, else Fit. Neither for a small photo,
        // which fits at its actual size, nor for a video, whose framing is chosen in its controls.
        Kirigami.Action {
            id: fitAction

            icon.name: "zoom-fit-best"
            text: KI18n.i18nc("@action:intoolbar Zoom so that the whole photo is visible", "Fit")
            displayHint: toolbarPriority.displayHint(fitAction)
            shortcut: "F"
            visible: page.viewer.hasMedia && !page.showsVideo && !page.viewTransform.fitToWindow
            enabled: page.isCurrentPage && visible
            onTriggered: page.viewTransform.fitToWindow = true
        },
        Kirigami.Action {
            id: actualSizeAction

            readonly property bool applicable: page.viewer.hasMedia && !page.showsVideo
                                               && page.viewTransform.scale !== 1

            icon.name: "zoom-original"
            text: KI18n.i18nc("@action:intoolbar Zoom to 100 %", "Actual Size")
            displayHint: toolbarPriority.displayHint(actualSizeAction)
            shortcut: "Ctrl+0"
            visible: applicable && page.viewTransform.fitToWindow
            enabled: page.isCurrentPage && applicable  // its key also from another zoom, while the button is Fit
            onTriggered: page.zoomAroundCenter(() => page.viewTransform.showActualSize())
        },
        // Left of the rotate buttons, so they stay where they are when it appears.
        Kirigami.Action {
            id: saveRotationAction

            icon.name: "document-save"
            text: KI18n.i18nc("@action:intoolbar", "Save Rotation")
            displayHint: toolbarPriority.displayHint(saveRotationAction)
            shortcut: StandardKey.Save
            visible: page.viewer.hasMedia && !page.showsVideo && page.viewTransform.rotationAngle !== 0
                     && page.mediaActions.canSaveRotation(page.viewer.mimeType)
            enabled: page.isCurrentPage && !page.mediaActions.busy
            onTriggered: page.saveRotationRequested()
        },
        Kirigami.Action {
            id: rotateLeftAction

            icon.name: "object-rotate-left"
            text: KI18n.i18nc("@action:intoolbar", "Rotate Left")
            displayHint: toolbarPriority.displayHint(rotateLeftAction)
            shortcut: "Ctrl+L"
            visible: page.viewer.hasMedia && !page.showsVideo  // videos are not rotated
            enabled: page.isCurrentPage && visible
            onTriggered: page.viewTransform.rotateCounterclockwise()
        },
        Kirigami.Action {
            id: rotateRightAction

            icon.name: "object-rotate-right"
            text: KI18n.i18nc("@action:intoolbar", "Rotate Right")
            displayHint: toolbarPriority.displayHint(rotateRightAction)
            shortcut: "Ctrl+R"
            visible: page.viewer.hasMedia && !page.showsVideo
            enabled: page.isCurrentPage && visible
            onTriggered: page.viewTransform.rotateClockwise()
        },
        ShareAction {
            id: shareAction

            displayHint: toolbarPriority.displayHint(shareAction)
            mimeType: page.viewer.mimeType
            copy: copyAction
            visible: page.fileObtainable
            enabled: page.isCurrentPage && !page.mediaActions.busy
            onTargetChosen: target => page.shareRequested(target)
        },
        // A library video on another computer is downloaded instead of copied.
        Kirigami.Action {
            id: downloadAction

            icon.name: "download"
            text: KI18n.i18nc("@action:inmenu", "Download…")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            visible: page.showsVideo && page.viewer.fromLibrary && page.connection.localLibraryDir.length === 0
            onTriggered: page.downloadRequested()
        },
        // A library item, on the server, for a user an admin allowed to; the Delete key too.
        Kirigami.Action {
            id: deleteAction

            readonly property bool offered: page.viewer.fromLibrary && page.connection.mayDeleteMedia

            icon.name: "edit-delete"
            text: KI18n.i18nc("@action:inmenu", "Delete…")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            shortcut: StandardKey.Delete
            visible: offered
            enabled: page.isCurrentPage && offered && page.viewer.hasMedia && !page.presenting
            onTriggered: page.deleteRequested()
        },
        // A local file, where Dolphin can restore it; the Delete key too, as for a library item.
        Kirigami.Action {
            id: trashAction

            readonly property bool offered: page.viewer.hasMedia && !page.viewer.fromLibrary

            icon.name: "user-trash"
            text: KI18n.i18nc("@action:inmenu", "Move to Trash")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            shortcut: StandardKey.Delete
            visible: offered
            enabled: page.isCurrentPage && offered && !page.presenting
            onTriggered: page.trashRequested()
        },
        Kirigami.Action {
            id: openFolderAction

            icon.name: "document-open-folder"
            text: KI18n.i18nc("@action:inmenu", "Open Containing Folder")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            // A library item's file is only reachable when the server runs on this computer.
            visible: page.viewer.hasMedia && (!page.viewer.fromLibrary || page.connection.localLibraryDir.length > 0)
            onTriggered: page.openFolderRequested()
        },
        // Not for a video the server would refuse; not while an upload runs, as its list is fixed then.
        Kirigami.Action {
            id: importAction

            icon.name: "cloud-upload"
            text: KI18n.i18nc("@action:intoolbar", "Import to Server")
            displayHint: toolbarPriority.displayHint(importAction)
            visible: page.connection.state === Connection.State.LoggedIn && page.viewer.hasMedia
                     && !page.viewer.fromLibrary && (!page.showsVideo || page.connection.videoSupport)
            enabled: !page.uploader.running

            Kirigami.Action {
                icon.name: page.showsVideo ? "video-x-generic" : "image-x-generic"
                text: page.showsVideo ? KI18n.i18nc("@action:inmenu Import to the server", "This Video")
                                      : KI18n.i18nc("@action:inmenu Import to the server", "This Image")
                onTriggered: page.uploadMediaRequested()
            }
            Kirigami.Action {
                icon.name: "folder-pictures"
                text: KI18n.i18nc("@action:inmenu Import to the server", "This Folder")
                onTriggered: page.uploadFolderRequested()
            }
        },
        Kirigami.Action {
            readonly property bool loggedIn: page.connection.state === Connection.State.LoggedIn

            icon.name: loggedIn ? "configure" : "network-server"
            text: loggedIn ? KI18n.i18nc("@action:inmenu", "Settings…")
                           : KI18n.i18nc("@action:inmenu", "Connect to Server…")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onTriggered: page.serverPageRequested()
        }
    ]

    ToolbarPriority {
        id: toolbarPriority

        groups: [
            [{action: rotateLeftAction, labelled: false}, {action: rotateRightAction, labelled: false}],
            [{action: saveRotationAction, labelled: true}],
            [{action: librarySlideshowAction, labelled: true}, {action: folderSlideshowAction, labelled: true}],
            [{action: shareAction, labelled: true}],
            [{action: zoomOutAction, labelled: false}, {action: zoomInAction, labelled: false}],
            [{action: fitAction, labelled: true}, {action: actualSizeAction, labelled: true}],
            [{action: importAction, labelled: true}]
        ]
        allActions: page.actions
        // A little to spare: Kirigami's buttons may differ from the probes by a few pixels, e.g. a menu arrow.
        availableWidth: page.toolbarWidth - Kirigami.Units.gridUnit
        iconButtonWidth: iconButtonProbe.implicitWidth
        labelOverhead: labelledButtonProbe.implicitWidth - probeMetrics.advanceWidth(labelledButtonProbe.text)
        font: labelledButtonProbe.font
    }

    // Kirigami's own header: its toolbar is found among its children.
    readonly property real toolbarWidth: {
        const toolBar = findToolBar(globalToolBarItem);
        return toolBar ? toolBar.width : width;
    }

    function findToolBar(item: Item): Kirigami.ActionToolBar {
        if (!item) {
            return null;
        }
        if (item instanceof Kirigami.ActionToolBar) {
            return item as Kirigami.ActionToolBar;
        }
        for (const child of item.children) {
            const found = findToolBar(child);
            if (found) {
                return found;
            }
        }
        return null;
    }

    // Probes to measure Kirigami's toolbar buttons: flat, icon only or with a label.
    Controls.ToolButton {
        id: iconButtonProbe

        visible: false
        display: Controls.AbstractButton.IconOnly
        icon.name: "zoom-in"
    }

    Controls.ToolButton {
        id: labelledButtonProbe

        visible: false
        display: Controls.AbstractButton.TextBesideIcon
        icon.name: "zoom-fit-best"
        text: "Fit"
    }

    FontMetrics {
        id: probeMetrics

        font: labelledButtonProbe.font
    }

    function zoomAround(viewportPoint: point, zoomAction: var) {
        const relativeX = (viewport.contentX + viewportPoint.x - mediaFrame.x) / mediaFrame.width;
        const relativeY = (viewport.contentY + viewportPoint.y - mediaFrame.y) / mediaFrame.height;

        zoomAction();  // updates the bindings below, including mediaFrame's position and size

        const wantedX = mediaFrame.x + relativeX * mediaFrame.width - viewportPoint.x;
        const wantedY = mediaFrame.y + relativeY * mediaFrame.height - viewportPoint.y;
        const maximumX = viewport.contentWidth - viewport.width;
        const maximumY = viewport.contentHeight - viewport.height;
        viewport.contentX = Math.max(0, Math.min(wantedX, maximumX));
        viewport.contentY = Math.max(0, Math.min(wantedY, maximumY));
    }

    function zoomAroundCenter(zoomAction: var) {
        zoomAround(Qt.point(viewport.width / 2, viewport.height / 2), zoomAction);
    }

    // Exclusive, so choosing the checked order again keeps it checked.
    Controls.ActionGroup {
        id: slideshowOrderGroup
    }

    Shortcut {
        sequence: "F5"
        enabled: page.isCurrentPage && page.canStartSlideshow && !page.presenting
        onActivated: page.slideshow.start(page.slideshow.order)
    }

    Shortcut {
        sequences: [StandardKey.Cancel]
        enabled: page.isCurrentPage && page.immersive
        onActivated: {
            if (page.presenting) {
                page.slideshow.stop();
            } else {
                page.videoFullScreen = false;
            }
        }
    }

    Shortcut {
        sequence: "F11"
        enabled: page.isCurrentPage && page.showsVideo && !page.presenting
        onActivated: page.videoFullScreen = !page.videoFullScreen
    }

    Shortcut {
        sequence: "Space"
        enabled: page.isCurrentPage && (page.presenting || page.showsVideo)
        onActivated: page.togglePlayback()
    }

    Shortcut {
        sequence: "Shift+Left"
        enabled: page.isCurrentPage && page.showsVideo
        onActivated: page.seekBy(-page.seekStepMs)
    }

    Shortcut {
        sequence: "Shift+Right"
        enabled: page.isCurrentPage && page.showsVideo
        onActivated: page.seekBy(page.seekStepMs)
    }

    readonly property int seekStepMs: 5000

    function togglePlayback(): void {
        if (page.presenting) {
            page.slideshow.paused ? page.slideshow.resume() : page.slideshow.pause();  // the video follows
            return;
        }

        mediaPlayer.playing ? mediaPlayer.pause() : mediaPlayer.play();
    }

    // Turned as the file says: phones store portrait videos sideways.
    function loadedVideoDisplaySize(): size {
        const resolution = mediaPlayer.metaData.value(MediaMetaData.Resolution);
        if (!resolution) {
            return Qt.size(0, 0);
        }
        const turned = (mediaPlayer.metaData.value(MediaMetaData.Orientation) ?? 0) % 180 !== 0;
        return turned ? Qt.size(resolution.height, resolution.width) : resolution;
    }

    function seekBy(milliseconds: int): void {
        mediaPlayer.position = Math.max(0, Math.min(mediaPlayer.duration, mediaPlayer.position + milliseconds));
    }

    MediaPlayer {
        id: mediaPlayer

        property bool startPending: false  // where to start is set once the video has loaded

        source: page.showsVideo && page.isCurrentPage ? page.videoPlayer.source : ""
        playbackRate: page.videoPlayer.speed
        videoOutput: videoSurface
        audioOutput: AudioOutput {
            volume: page.videoPlayer.volume
            muted: page.videoPlayer.muted
        }

        onSourceChanged: {
            if (source.toString().length > 0) {
                startPending = page.videoPlayer.startPositionMs > 0;
                if (slideshowVideo.videoMayPlay) {  // reached while a slideshow is paused, it waits for it
                    play();
                }
            }
        }
        onMediaStatusChanged: {
            if (mediaStatus === MediaPlayer.LoadedMedia && page.showsLocalVideo) {
                page.viewer.setVideoDisplaySize(page.loadedVideoDisplaySize());  // only the file tells it
            }
            if (startPending && (mediaStatus === MediaPlayer.LoadedMedia || mediaStatus === MediaPlayer.BufferedMedia)) {
                startPending = false;
                position = page.videoPlayer.startPositionMs;
            }
            if (mediaStatus === MediaPlayer.EndOfMedia) {
                page.slideshow.videoEnded();
            }
        }
        // A refused URL gets one new one; the player decides.
        onErrorOccurred: (error, errorString) => page.videoPlayer.reportPlaybackError(errorString, position)
    }

    SlideshowVideo {
        id: slideshowVideo

        slideshow: page.slideshow
        showsVideo: page.showsVideo
        onPlayRequested: mediaPlayer.play()
        onPauseRequested: mediaPlayer.pause()
    }

    Binding {
        target: page.slideshow
        property: "waitingForVideo"
        value: page.showsVideo && page.videoPlayer.errorMessage.length === 0
    }

    Component {
        id: videoControlsComponent

        VideoControls {
            videoPlayer: page.videoPlayer
            playing: mediaPlayer.playing
            position: mediaPlayer.position
            duration: mediaPlayer.duration
            seekable: mediaPlayer.seekable
            onPlayPauseRequested: page.togglePlayback()  // in a slideshow, the slideshow too
            onSeekRequested: position => mediaPlayer.position = position
            fullScreen: page.videoFullScreen
            fullScreenButtonShown: !page.presenting  // a slideshow is full screen anyway
            floating: page.immersive
            onFullScreenRequested: fullScreen => page.videoFullScreen = fullScreen
        }
    }

    Binding {
        target: page.viewTransform
        property: "viewportSize"
        value: Qt.size(viewport.width, viewport.height)
    }

    TagPane {
        id: tagPane

        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        width: tagPaneEdge.shownWidth
        visible: page.tagPaneLayout.open && page.tagEditor.canEdit && !page.immersive
        tagEditor: page.tagEditor
        layout: page.tagPaneLayout
        offersNewAlbum: true
        onTagSearchRequested: text => page.tagSearchRequested(text)
        onNewAlbumRequested: typedName => page.newAlbumRequested(typedName)
        onAlbumOverviewRequested: albumName => page.albumOverviewRequested(albumName)
    }

    SidebarEdge {
        id: tagPaneEdge

        sidebarWidth: page.tagPaneWidth
        availableWidth: page.width
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: tagPane.right
        visible: tagPane.visible
    }

    // The content is at least as large as the viewport, so a small photo or video stays centred.
    Flickable {
        id: viewport

        objectName: "mediaArea"

        anchors.fill: parent
        anchors.leftMargin: tagPane.visible ? tagPane.width + tagPaneEdge.width : 0
        visible: page.viewer.hasMedia
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        contentWidth: Math.max(width, page.viewTransform.displayedSize.width)
        contentHeight: Math.max(height, page.viewTransform.displayedSize.height)

        Item {
            id: mediaFrame

            x: (viewport.contentWidth - width) / 2
            y: (viewport.contentHeight - height) / 2
            width: page.viewTransform.displayedSize.width
            height: page.viewTransform.displayedSize.height

            Loader {
                id: mediaLoader

                anchors.centerIn: parent
                width: page.viewTransform.mediaSize.width * page.viewTransform.scale
                height: page.viewTransform.mediaSize.height * page.viewTransform.scale
                rotation: page.viewTransform.rotationAngle

                // Image shows only the first frame of an animation.
                sourceComponent: page.showsLocalVideo ? videoBackground
                                                      : page.viewer.imageAnimated ? animatedImage : stillImage
            }

            VideoOutput {
                id: videoSurface

                anchors.fill: mediaLoader
                visible: page.showsVideo
                fillMode: VideoOutput.PreserveAspectFit
            }
        }

        // Handlers live in the content item, so event positions are in content coordinates.

        // WheelHandler takes only mice by default; on Wayland a mouse wheel may come from a "touchpad".
        WheelHandler {
            target: null
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: event => page.zoomAround(
                Qt.point(event.x - viewport.contentX, event.y - viewport.contentY),
                () => page.viewTransform.zoomBySteps(event.angleDelta.y / 120))  // 120 = one wheel notch
        }

        PinchHandler {
            id: pinchHandler

            target: null
            onScaleChanged: delta => page.zoomAround(
                Qt.point(pinchHandler.centroid.position.x - viewport.contentX,
                         pinchHandler.centroid.position.y - viewport.contentY),
                () => page.viewTransform.zoomBy(delta))
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            enabled: page.viewer.hasMedia  // else the menu would be empty
            onTapped: mediaMenu.popup()
        }

        TapHandler {
            onDoubleTapped: eventPoint => page.zoomAround(
                Qt.point(eventPoint.position.x - viewport.contentX, eventPoint.position.y - viewport.contentY),
                () => page.viewTransform.fitToWindow ? page.viewTransform.showActualSize()
                                                     : page.viewTransform.fitToWindow = true)
        }
    }

    // The page's own actions, so it shows and enables them as the toolbar does.
    Components.ConvergentContextMenu {
        id: mediaMenu

        objectName: "mediaMenu"
        actions: [
            copyAction,
            downloadAction,
            openFolderAction,
            separatorAction,
            rotateLeftAction,
            rotateRightAction,
            saveRotationAction,
            importSeparatorAction,
            importAction,
            deleteSeparatorAction,
            deleteAction,
            trashAction
        ]
    }

    Kirigami.Action {
        id: previousAction

        icon.name: "go-previous"
        text: KI18n.i18nc("@action:intoolbar Previous item in the folder or the library", "Previous")
        shortcut: "Left"
        enabled: page.isCurrentPage && page.canStep && page.navigator.canGoToPrevious
        onTriggered: page.navigator.goToPrevious()
    }

    Kirigami.Action {
        id: nextAction

        icon.name: "go-next"
        text: KI18n.i18nc("@action:intoolbar Next item in the folder or the library", "Next")
        shortcut: "Right"
        enabled: page.isCurrentPage && page.canStep && page.navigator.canGoToNext
        onTriggered: page.navigator.goToNext()
    }

    // In the Share and right-click menus; Ctrl+C reaches it unless a text field, e.g. while editing tags, takes it
    // first.
    Kirigami.Action {
        id: copyAction

        icon.name: "edit-copy"
        text: page.showsVideo ? KI18n.i18nc("@action:inmenu", "Copy Video")
                              : KI18n.i18nc("@action:inmenu", "Copy Image")
        shortcut: StandardKey.Copy
        visible: page.fileObtainable
        enabled: page.isCurrentPage && visible && !page.mediaActions.busy
        onTriggered: page.copyRequested()
    }

    // The menu's separators; declared inside it, they would replace its actions.
    Kirigami.Action {
        id: separatorAction

        separator: true
        visible: rotateLeftAction.visible
    }

    Kirigami.Action {
        id: importSeparatorAction

        separator: true
        visible: importAction.visible
    }

    Kirigami.Action {
        id: deleteSeparatorAction

        separator: true
        visible: deleteAction.visible || trashAction.visible
    }

    // The file changed under the same address: a new image item reads it again.
    Connections {
        target: page.viewer

        function onImageFileChanged() {
            mediaLoader.active = false;
            mediaLoader.active = true;
        }
    }

    Component {
        id: stillImage

        Image {
            source: page.viewer.mediaSource
            cache: false  // a file can change under the same address, e.g. a rotation saved into it
            autoTransform: true
            asynchronous: true
            smooth: true
            mipmap: true
        }
    }

    Component {
        id: videoBackground

        Rectangle {
            color: "black"
        }
    }

    Component {
        id: animatedImage

        AnimatedImage {
            source: page.viewer.mediaSource
            smooth: true
        }
    }

    Controls.BusyIndicator {
        objectName: "mediaBusy"
        anchors.centerIn: parent
        running: page.viewer.loading || (mediaLoader.item as Image)?.status === Image.Loading
                 || (page.showsVideo && (page.videoPlayer.waitingForSource
                                         || mediaPlayer.mediaStatus === MediaPlayer.LoadingMedia
                                         || mediaPlayer.mediaStatus === MediaPlayer.StalledMedia))
        visible: running
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: page.showsVideo && page.videoPlayer.errorMessage.length > 0

        icon.name: "data-error"
        text: KI18n.i18nc("@info:placeholder %1 is a file name", "Cannot play %1",
                          PlainText.shown(page.viewer.fileName))
        explanation: PlainText.shown(page.videoPlayer.errorMessage)
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: !page.viewer.hasMedia && page.viewer.errorMessage.length === 0 && !page.viewer.loading

        icon.name: "image-x-generic"
        text: KI18n.i18nc("@info:placeholder", "Nothing open")
    }

    Kirigami.PlaceholderMessage {
        objectName: "mediaError"
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: page.viewer.errorMessage.length > 0 || (mediaLoader.item as Image)?.status === Image.Error

        icon.name: "data-error"
        text: KI18n.i18nc("@info:placeholder %1 is a file name", "Cannot open %1",
                          PlainText.shown(page.viewer.fileName))
        explanation: PlainText.shown(page.viewer.errorMessage)
    }

    MediaDetailsZone {
        id: detailsZone

        objectName: "detailsZone"
        anchors.left: tagPane.visible ? tagPaneEdge.right : parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: page.viewer.hasMedia && !page.immersive
        viewer: page.viewer
        tagEditor: page.tagEditor
        tagPaneLayout: page.tagPaneLayout
        pinned: tagPane.visible
        held: (detailsZone.controlsBar as VideoControls)?.menuOpen ?? false
        availableHeight: page.height
        controls: page.showsVideo ? videoControlsComponent : null
    }

    Component {
        id: slideshowControlsComponent

        SlideshowControls {
            slideshow: page.slideshow
            navigator: page.navigator
        }
    }

    // A slideshow's bar at the top, a video's controls at the bottom
    FloatingControls {
        id: immersiveControls

        objectName: "immersiveControls"
        anchors.fill: parent
        visible: page.immersive
        controls: page.showsVideo ? videoControlsComponent : null
        topControls: page.presenting ? slideshowControlsComponent : null
        held: (page.videoFullScreen && !mediaPlayer.playing)
              || ((immersiveControls.controlsItem as VideoControls)?.menuOpen ?? false)
              || variantsButton.hovered || variantsButton.menuOpen
    }

    // Above the footer's place, also while that is hidden: it must not move away when the footer opens under the
    // pointer. In full screen it comes and goes with the video's controls.
    VariantsButton {
        id: variantsButton

        objectName: "variantsButton"
        anchors.horizontalCenter: detailsZone.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Kirigami.Units.smallSpacing
                              + (page.immersive ? Kirigami.Units.gridUnit + (immersiveControls.controlsItem?.height ?? 0)
                                                : detailsZone.contentHeight)
        visible: page.isCurrentPage && hasVariants && !page.presenting && page.viewer.hasMedia
                 && (!page.videoFullScreen || immersiveControls.shown)
        variants: page.variants
        canChoose: page.canStep
        maximumMenuWidth: detailsZone.width - Kirigami.Units.gridUnit * 2
    }
}
