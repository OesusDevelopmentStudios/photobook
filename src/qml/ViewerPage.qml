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
    required property Slideshow slideshow
    required property Connection connection
    required property TagEditor tagEditor
    required property TagPaneLayout tagPaneLayout
    property bool tagsSearchable: true
    required property Uploader uploader
    required property ImageActions imageActions
    required property VideoPlayer videoPlayer

    signal serverPageRequested()
    signal libraryRequested()
    signal tagSearchRequested(string text)
    signal albumOverviewRequested(string albumName)  // from the tag pane, for the item shown
    signal uploadMediaRequested()
    signal uploadFolderRequested()
    signal copyRequested()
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

    readonly property bool canStartSlideshow: canStep && viewer.hasMedia
                                              && (navigator.canGoToNext || navigator.canGoToPrevious)

    // Only the position: a long file name would push the controls around; the name is in the footer and title.
    title: navigator.currentIndex < 0 || navigator.mediaCount < 1
           ? ""
           : KI18n.i18nc("@title %1 is the item's position among the items, %2 their number", "%1 of %2",
                         navigator.currentIndex + 1, navigator.mediaCount)
    padding: 0

    background: Rectangle {
        color: page.immersive ? "black" : Kirigami.Theme.backgroundColor
    }

    // As Kirigami's own title (the position, shrinking and eliding), with Home before it in Back's place where there
    // is no Back.
    titleDelegate: RowLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: homeButton.visible ? homeButton.implicitWidth : 0
        Layout.maximumWidth: implicitWidth
        spacing: Kirigami.Units.smallSpacing

        Controls.ToolButton {
            id: homeButton

            objectName: "homeButton"
            visible: page.showsHome
            display: Controls.AbstractButton.IconOnly
            icon.name: "go-home"
            text: KI18n.i18nc("@action:button", "Library")
            onClicked: page.libraryRequested()

            Controls.ToolTip.text: KI18n.i18nc("@info:tooltip", "Go to the library")
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
        }

        Kirigami.Heading {
            objectName: "pageTitle"
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            // Kirigami's distance from the edge, when neither Back nor Home is before it
            Layout.leftMargin: !homeButton.visible && page.Kirigami.ColumnView.index === 0
                               ? Kirigami.Units.gridUnit - Kirigami.Units.mediumSpacing : 0
            text: page.title
            maximumLineCount: 1
            elide: Text.ElideRight
            textFormat: Text.PlainText
        }
    }

    actions: [
        Kirigami.Action {
            id: previousAction

            icon.name: "go-previous"
            text: KI18n.i18nc("@action:intoolbar Previous item in the folder or the library", "Previous")
            displayHint: toolbarPriority.displayHint(previousAction)
            shortcut: "Left"
            enabled: page.isCurrentPage && page.canStep && page.navigator.canGoToPrevious
            onTriggered: page.navigator.goToPrevious()
        },
        Kirigami.Action {
            id: nextAction

            icon.name: "go-next"
            text: KI18n.i18nc("@action:intoolbar Next item in the folder or the library", "Next")
            displayHint: toolbarPriority.displayHint(nextAction)
            shortcut: "Right"
            enabled: page.isCurrentPage && page.canStep && page.navigator.canGoToNext
            onTriggered: page.navigator.goToNext()
        },
        // Library images play in the library's order, so there is no order to choose.
        Kirigami.Action {
            id: librarySlideshowAction

            icon.name: "media-playback-start"
            text: KI18n.i18nc("@action:intoolbar", "Slideshow")
            displayHint: toolbarPriority.displayHint(librarySlideshowAction)
            visible: page.navigator.browsingLibrary
            enabled: page.canStartSlideshow
            onTriggered: page.slideshow.start(page.slideshow.order)
        },
        Kirigami.Action {
            id: folderSlideshowAction

            icon.name: "media-playback-start"
            text: KI18n.i18nc("@action:intoolbar", "Slideshow")
            displayHint: toolbarPriority.displayHint(folderSlideshowAction)
            visible: !page.navigator.browsingLibrary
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
            enabled: page.isCurrentPage && page.viewTransform.canZoomOut
            onTriggered: page.zoomAroundCenter(() => page.viewTransform.zoomOut())
        },
        Kirigami.Action {
            id: zoomInAction

            icon.name: "zoom-in"
            text: KI18n.i18nc("@action:intoolbar", "Zoom In")
            displayHint: toolbarPriority.displayHint(zoomInAction)
            shortcut: StandardKey.ZoomIn
            enabled: page.isCurrentPage && page.viewTransform.canZoomIn
            onTriggered: page.zoomAroundCenter(() => page.viewTransform.zoomIn())
        },
        Kirigami.Action {
            id: fitAction

            icon.name: "zoom-fit-best"
            text: KI18n.i18nc("@action:intoolbar Zoom so that the whole photo or video is visible", "Fit")
            displayHint: toolbarPriority.displayHint(fitAction)
            shortcut: "F"
            visible: !page.showsVideo  // a video's framing is chosen in its controls
            enabled: page.isCurrentPage && page.viewer.hasMedia && !page.showsVideo && !page.viewTransform.fitToWindow
            onTriggered: page.viewTransform.fitToWindow = true
        },
        Kirigami.Action {
            id: actualSizeAction

            icon.name: "zoom-original"
            text: KI18n.i18nc("@action:intoolbar Zoom to 100 %", "Actual Size")
            displayHint: toolbarPriority.displayHint(actualSizeAction)
            shortcut: "Ctrl+0"
            visible: !page.showsVideo
            enabled: page.isCurrentPage && page.viewer.hasMedia && !page.showsVideo && page.viewTransform.scale !== 1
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
                     && page.imageActions.canSaveRotation(page.viewer.mimeType)
            enabled: page.isCurrentPage && !page.imageActions.busy
            onTriggered: page.saveRotationRequested()
        },
        Kirigami.Action {
            id: rotateLeftAction

            icon.name: "object-rotate-left"
            text: KI18n.i18nc("@action:intoolbar", "Rotate Left")
            displayHint: toolbarPriority.displayHint(rotateLeftAction)
            shortcut: "Ctrl+L"
            enabled: page.isCurrentPage && page.viewer.hasMedia && !page.showsVideo  // the server turns images only
            onTriggered: page.viewTransform.rotateCounterclockwise()
        },
        Kirigami.Action {
            id: rotateRightAction

            icon.name: "object-rotate-right"
            text: KI18n.i18nc("@action:intoolbar", "Rotate Right")
            displayHint: toolbarPriority.displayHint(rotateRightAction)
            shortcut: "Ctrl+R"
            enabled: page.isCurrentPage && page.viewer.hasMedia && !page.showsVideo
            onTriggered: page.viewTransform.rotateClockwise()
        },
        // In the menu; Ctrl+C reaches it unless a text field, e.g. while editing tags, takes it first.
        Kirigami.Action {
            id: copyAction

            icon.name: "edit-copy"
            text: page.showsVideo ? KI18n.i18nc("@action:inmenu", "Copy Video")
                                  : KI18n.i18nc("@action:inmenu", "Copy Image")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            shortcut: StandardKey.Copy
            // A library video only from a server on this computer: from another one it is downloaded instead.
            enabled: page.isCurrentPage && page.viewer.hasMedia && !page.imageActions.busy
                     && (!page.showsVideo || !page.viewer.fromLibrary || page.connection.localLibraryDir.length > 0)
            onTriggered: page.copyRequested()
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
            // A library image's file is only reachable when the server runs on this computer.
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
            [{action: previousAction, labelled: false}, {action: nextAction, labelled: false}],
            [{action: rotateLeftAction, labelled: false}, {action: rotateRightAction, labelled: false}],
            [{action: saveRotationAction, labelled: true}],
            [{action: librarySlideshowAction, labelled: true}, {action: folderSlideshowAction, labelled: true}],
            [{action: zoomOutAction, labelled: false}, {action: zoomInAction, labelled: false}],
            [{action: fitAction, labelled: true}],
            [{action: actualSizeAction, labelled: true}],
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
        const relativeX = (flickable.contentX + viewportPoint.x - mediaFrame.x) / mediaFrame.width;
        const relativeY = (flickable.contentY + viewportPoint.y - mediaFrame.y) / mediaFrame.height;

        zoomAction();  // updates the bindings below, including mediaFrame's position and size

        const wantedX = mediaFrame.x + relativeX * mediaFrame.width - viewportPoint.x;
        const wantedY = mediaFrame.y + relativeY * mediaFrame.height - viewportPoint.y;
        const maximumX = flickable.contentWidth - flickable.width;
        const maximumY = flickable.contentHeight - flickable.height;
        flickable.contentX = Math.max(0, Math.min(wantedX, maximumX));
        flickable.contentY = Math.max(0, Math.min(wantedY, maximumY));
    }

    function zoomAroundCenter(zoomAction: var) {
        zoomAround(Qt.point(flickable.width / 2, flickable.height / 2), zoomAction);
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
        videoOutput: videoOutput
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
        value: Qt.size(flickable.width, flickable.height)
    }

    TagPane {
        id: tagPane

        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        width: Kirigami.Units.gridUnit * 14
        visible: page.tagPaneLayout.open && page.tagEditor.canEdit && !page.immersive
        tagEditor: page.tagEditor
        layout: page.tagPaneLayout
        searchable: page.tagsSearchable
        onTagSearchRequested: text => page.tagSearchRequested(text)
        onAlbumOverviewRequested: albumName => page.albumOverviewRequested(albumName)
    }

    Kirigami.Separator {
        id: tagPaneSeparator

        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: tagPane.right
        visible: tagPane.visible
    }

    // The content is at least as large as the viewport, so a small image stays centred.
    Flickable {
        id: flickable

        objectName: "mediaArea"

        anchors.fill: parent
        anchors.leftMargin: tagPane.visible ? tagPane.width + tagPaneSeparator.width : 0
        visible: page.viewer.hasMedia
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        contentWidth: Math.max(width, page.viewTransform.displayedSize.width)
        contentHeight: Math.max(height, page.viewTransform.displayedSize.height)

        Item {
            id: mediaFrame

            x: (flickable.contentWidth - width) / 2
            y: (flickable.contentHeight - height) / 2
            width: page.viewTransform.displayedSize.width
            height: page.viewTransform.displayedSize.height

            Loader {
                id: mediaLoader

                anchors.centerIn: parent
                width: page.viewTransform.imageSize.width * page.viewTransform.scale
                height: page.viewTransform.imageSize.height * page.viewTransform.scale
                rotation: page.viewTransform.rotationAngle

                // Image shows only the first frame of an animation.
                sourceComponent: page.showsLocalVideo ? videoBackground
                                                      : page.viewer.imageAnimated ? animatedImage : stillImage
            }

            VideoOutput {
                id: videoOutput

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
                Qt.point(event.x - flickable.contentX, event.y - flickable.contentY),
                () => page.viewTransform.zoomBySteps(event.angleDelta.y / 120))  // 120 = one wheel notch
        }

        PinchHandler {
            id: pinchHandler

            target: null
            onScaleChanged: delta => page.zoomAround(
                Qt.point(pinchHandler.centroid.position.x - flickable.contentX,
                         pinchHandler.centroid.position.y - flickable.contentY),
                () => page.viewTransform.zoomBy(delta))
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: mediaMenu.popup()
        }

        TapHandler {
            onDoubleTapped: eventPoint => page.zoomAround(
                Qt.point(eventPoint.position.x - flickable.contentX, eventPoint.position.y - flickable.contentY),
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

    // The menu's separators; declared inside it, they would replace its actions.
    Kirigami.Action {
        id: separatorAction

        separator: true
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
        text: KI18n.i18nc("@info:placeholder %1 is a file name", "Cannot play %1", page.viewer.fileName)
        explanation: page.videoPlayer.errorMessage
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
        text: KI18n.i18nc("@info:placeholder %1 is a file name", "Cannot open %1", page.viewer.fileName)
        explanation: page.viewer.errorMessage
    }

    MediaDetailsZone {
        id: detailsZone

        anchors.left: tagPane.visible ? tagPaneSeparator.right : parent.left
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

        anchors.fill: parent
        visible: page.immersive
        controls: page.showsVideo ? videoControlsComponent : null
        topControls: page.presenting ? slideshowControlsComponent : null
        held: (page.videoFullScreen && !mediaPlayer.playing)
              || ((immersiveControls.controlsItem as VideoControls)?.menuOpen ?? false)
    }
}
