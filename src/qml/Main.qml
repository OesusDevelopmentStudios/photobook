// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import org.kde.kirigami as Kirigami
import org.kde.ki18n

Kirigami.ApplicationWindow {
    id: root

    required property AppManager appManager
    required property bool openedAtStart

    title: appManager.viewer.hasMedia
        ? KI18n.i18nc("@title:window %1 is a file name", "%1 — Photobook", appManager.viewer.fileName)
        : KI18n.i18nc("@title:window", "Photobook")

    width: Kirigami.Units.gridUnit * 50
    height: Kirigami.Units.gridUnit * 35
    // A sidebar and a usable column beside it, e.g. Settings' categories and their settings
    minimumWidth: Kirigami.Units.gridUnit * 34

    // Only the media on screen: a slideshow, or a video in full screen
    readonly property bool immersive: (pageStack.currentItem as ViewerPage)?.immersive ?? false

    pageStack.globalToolBar.style: immersive ? Kirigami.ApplicationHeaderStyle.None
                                             : Kirigami.ApplicationHeaderStyle.Auto

    // Restoring the kept login has begun by now; if nothing was kept, the welcome page follows.
    pageStack.initialPage: {
        if (openedAtStart) {
            return viewerPage;
        }
        const state = appManager.connection.state;
        return state === Connection.State.RestoringLogin || state === Connection.State.LoggedIn ? libraryPage
                                                                                               : welcomePage;
    }

    // Back only: going forward again is a click on the same image or page.
    pageStack.globalToolBar.showNavigationButtons: Kirigami.ApplicationHeaderStyle.ShowBackButton

    // One page at a time: side by side, the image would get only part of a wide window.
    pageStack.columnView.columnResizeMode: Kirigami.ColumnView.SingleColumn

    function showServerPage() {
        const loggedIn = appManager.connection.state === Connection.State.LoggedIn;
        pageStack.push(loggedIn ? settingsPage : connectPage);
    }

    function showLibrary() {
        afterChangesSettled(appManager.tagEditor, showLibraryNow);
    }

    // Pushed, so Back returns where it was opened from; the album's media load meanwhile.
    // highlightMediaId: an item to show highlighted in it, e.g. the viewer's; -1 for none
    function showAlbumOverview(albumName: string, highlightMediaId: int) {
        appManager.openAlbumOverview(albumName);
        pageStack.push(albumOverviewPage, {highlightMediaId: highlightMediaId});
    }

    function showLibraryNow() {
        const pages = pageStack.items;
        for (let index = pages.length - 1; index >= 0; --index) {
            if (pages[index] instanceof LibraryPage) {
                pageStack.pop(pages[index]);
                return;
            }
        }
        pageStack.replace(libraryPage);
    }

    // Whichever editor (tag, hidden filter or bulk tag) has unsaved changes that leaving would lose.
    property var editorToSettle: null
    property var actionAfterChanges: null

    function afterChangesSettled(editor, action) {
        if (!editor.hasChanges) {
            action();
            return;
        }

        editorToSettle = editor;
        actionAfterChanges = action;
        unsavedChangesDialog.open();
    }

    // The selection stays, for coming back.
    function leaveLibrary(action) {
        afterChangesSettled(appManager.bulkTagEditor, action);
    }

    function showWelcome() {
        pageStack.clear();
        pageStack.push(welcomePage);
    }

    // Pushed, so going back returns to the current page.
    function showUploadPage() {
        pageStack.push(uploadPage);
    }

    // For the drop zones; see DropOverlay.zonesFor()
    readonly property string pageKind: {
        const page = pageStack.currentItem;
        if (page instanceof LibraryPage) {
            return "library";
        }
        if (page instanceof AlbumOverviewPage) {
            return "albumOverview";
        }
        if (page instanceof ViewerPage) {
            return "viewer";
        }
        return page instanceof WelcomePage ? "welcome" : "";
    }

    // Dropped on a zone: uploaded (the Upload page opens with them listed) or opened in the viewer. Unsaved changes on
    // the page left are settled first.
    function takeDroppedItems(urls: list<url>, upload: bool) {
        const take = () => {
            const unreadable = upload ? appManager.uploader.addDropped(urls, false) : appManager.openDropped(urls);
            reportUnreadableDrops(unreadable);
            if (unreadable < urls.length) {
                upload ? showUploadPage() : showViewer();
            }
        };
        if (pageStack.currentItem instanceof LibraryPage) {
            leaveLibrary(take);
        } else {
            afterChangesSettled(appManager.tagEditor, take);
        }
    }

    function reportUnreadableDrops(count: int) {
        if (count > 0) {
            showPassiveNotification(KI18n.i18ncp("@info", "The dropped item could not be read.",
                                                 "%1 dropped items could not be read.", count));
        }
    }

    // A dropped web image still on its way is not needed once the viewer is left.
    onPageKindChanged: {
        if (pageKind !== "viewer") {
            appManager.stopLoadingDropped();
        }
    }

    DropOverlay {
        anchors.fill: parent
        z: 1  // over the pages
        zones: zonesFor(root.pageKind, root.appManager.connection.state === Connection.State.LoggedIn, root.immersive)
        onUploadDropped: urls => root.takeDroppedItems(urls, true)
        onOpenDropped: urls => root.takeDroppedItems(urls, false)
    }

    Kirigami.Action {
        id: uploadStatusAction

        readonly property Uploader uploader: root.appManager.uploader

        visible: uploader.running
        icon.name: "cloud-upload"
        text: KI18n.i18nc("@info:tooltip %1 and %2 are numbers of files", "Uploading: %1 of %2 done",
                          uploader.filesDoneInRun, uploader.filesInRun)
        displayHint: Kirigami.DisplayHint.KeepVisible
        displayComponent: TransferIndicator {
            action: uploadStatusAction
            progress: uploadStatusAction.uploader.filesInRun > 0
                      ? uploadStatusAction.uploader.filesDoneInRun / uploadStatusAction.uploader.filesInRun : 0
        }
        onTriggered: root.leaveLibrary(root.showUploadPage)  // on another page, nothing to settle
    }

    // The menu is the indicator's own: a click on the action itself does nothing more.
    Kirigami.Action {
        id: downloadStatusAction

        readonly property Downloader downloader: root.appManager.downloader

        visible: downloader.running
        icon.name: "download"
        text: KI18n.i18nc("@info:tooltip %1 and %2 are numbers of files", "Downloading: %1 of %2 done",
                          downloader.filesDoneInRun, downloader.filesInRun)
        displayHint: Kirigami.DisplayHint.KeepVisible
        displayComponent: DownloadIndicator {
            action: downloadStatusAction
            progress: downloadStatusAction.downloader.runProgress
            fileName: downloadStatusAction.downloader.currentFileName
            filesDone: downloadStatusAction.downloader.filesDoneInRun
            filesInRun: downloadStatusAction.downloader.filesInRun
            onStopRequested: downloadStatusAction.downloader.stop()
        }
    }

    function addTransferStatus(page: Kirigami.Page) {
        page.actions.push(uploadStatusAction, downloadStatusAction);
    }

    // Pushed, so going back returns to the current page.
    function showViewer() {
        if (!(pageStack.currentItem instanceof ViewerPage)) {
            pageStack.push(viewerPage);
        }
    }

    // Settling an editor closes again, so this comes back here for the next editor or a running upload.
    onClosing: close => {
        const unsaved = [appManager.tagEditor, appManager.hiddenFilterEditor, appManager.bulkTagEditor].find(
            editor => editor.hasChanges);
        if (unsaved) {
            close.accepted = false;
            afterChangesSettled(unsaved, () => root.close());
        } else if (appManager.uploader.running && !quitDuringUpload) {
            close.accepted = false;
            runningUploadDialog.open();
        } else if (appManager.downloader.running && !quitDuringDownload) {
            close.accepted = false;
            runningDownloadDialog.open();
        }
    }

    property bool quitDuringUpload: false
    property bool quitDuringDownload: false

    // Quitting stops the downloads; the file on its way is removed.
    Kirigami.PromptDialog {
        id: runningDownloadDialog

        title: KI18n.i18nc("@title:window", "Download Running")
        subtitle: KI18n.i18nc("@info", "Quitting stops the download. The file not finished yet is removed.")
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: [
            Kirigami.Action {
                icon.name: "application-exit"
                text: KI18n.i18nc("@action:button", "Quit Anyway")
                onTriggered: {
                    root.quitDuringDownload = true;
                    root.close();
                }
            }
        ]
    }

    // Quitting stops an upload; leaving its page does not.
    Kirigami.PromptDialog {
        id: runningUploadDialog

        title: KI18n.i18nc("@title:window", "Upload Running")
        subtitle: KI18n.i18nc("@info", "Quitting stops the upload. The files not sent yet stay where they are.")
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: [
            Kirigami.Action {
                icon.name: "application-exit"
                text: KI18n.i18nc("@action:button", "Quit Anyway")
                onTriggered: {
                    root.quitDuringUpload = true;
                    root.close();
                }
            }
        ]
    }

    Kirigami.PromptDialog {
        id: unsavedChangesDialog

        readonly property bool filters: root.editorToSettle === root.appManager.hiddenFilterEditor
        readonly property bool bulk: root.editorToSettle === root.appManager.bulkTagEditor
        // With no image selected, bulk changes have nothing to apply to.
        readonly property bool canApply: bulk && root.appManager.bulkTagEditor.mediaCount > 0

        title: filters ? KI18n.i18nc("@title:window", "Unsaved Hidden Filters")
                       : bulk ? KI18n.i18nc("@title:window", "Tag Changes Not Applied")
                              : KI18n.i18nc("@title:window", "Unsaved Tags")
        subtitle: {
            if (filters) {
                return KI18n.i18nc("@info", "Save the changes to your hidden filters?");
            }

            if (!bulk) {
                return KI18n.i18nc("@info", "Save the changes to this item's tags?");
            }

            return canApply ? KI18n.i18ncp("@info", "Apply the tag changes to the selected item?",
                                           "Apply the tag changes to the %1 selected items?",
                                           root.appManager.bulkTagEditor.mediaCount)
                            : KI18n.i18nc("@info", "No item is selected to apply the tag changes to.");
        }
        standardButtons: {
            const keep = bulk ? (canApply ? Kirigami.Dialog.Apply : Kirigami.Dialog.NoButton) : Kirigami.Dialog.Save;
            return keep | Kirigami.Dialog.Discard | Kirigami.Dialog.Cancel;
        }

        onAccepted: root.editorToSettle.save()  // the action follows once saved
        onApplied: {
            root.editorToSettle.apply();  // the action follows once applied
            close();
        }
        onDiscarded: {
            if (bulk) {
                root.editorToSettle.clear();
            } else {
                root.editorToSettle.cancel();
            }
            close();
            root.runActionAfterChanges();
        }
        onRejected: {
            root.actionAfterChanges = null;
            root.editorToSettle = null;
        }
    }

    function runActionAfterChanges() {
        const action = actionAfterChanges;
        actionAfterChanges = null;
        editorToSettle = null;
        action?.();
    }

    Connections {
        target: root.editorToSettle
        ignoreUnknownSignals: true  // the bulk tag editor applies; the others save

        function onSaved() {
            root.runActionAfterChanges();
        }

        function onApplied() {
            root.runActionAfterChanges();
        }

        function onErrorMessageChanged() {
            if (root.editorToSettle.errorMessage.length > 0) {
                root.actionAfterChanges = null;
                root.editorToSettle = null;
            }
        }
    }

    readonly property string imagePatterns: "*.jpg *.jpeg *.png *.webp *.gif *.avif *.heic *.heif *.jxl *.tif *.tiff *.bmp"
    readonly property string videoPatterns: "*.mp4 *.m4v *.mov *.webm *.mkv *.avi"
    readonly property list<string> mediaNameFilters: [
        KI18n.i18nc("@item:inlistbox File type filter, %1 and %2 are lists of file patterns", "Images and videos (%1 %2)",
                    imagePatterns, videoPatterns),
        KI18n.i18nc("@item:inlistbox File type filter, %1 is a list of file patterns", "Images (%1)", imagePatterns),
        KI18n.i18nc("@item:inlistbox File type filter, %1 is a list of file patterns", "Videos (%1)", videoPatterns),
        KI18n.i18nc("@item:inlistbox File type filter", "All files (*)")
    ]

    FileDialog {
        id: openFileDialog

        title: KI18n.i18nc("@title:window", "Open File")
        nameFilters: root.mediaNameFilters
        onAccepted: {
            root.appManager.openFile(selectedFile);
            root.showViewer();
        }
    }

    FolderDialog {
        id: openFolderDialog

        title: KI18n.i18nc("@title:window", "Open Folder")
        onAccepted: {
            root.appManager.openFolder(selectedFolder);  // its first image follows once it is listed
            root.showViewer();
        }
    }

    DeleteDialog {
        id: deleteDialog

        property var deletion: null

        onDeleteConfirmed: deletion()
    }

    RenameAlbumDialog {
        id: renameAlbumDialog

        albums: root.appManager.albums
    }

    // Deleting on the server: asked first, naming how many.
    function confirmDeletion(count: int, deletion) {
        deleteDialog.count = count;
        deleteDialog.deletion = deletion;
        deleteDialog.open();
    }

    // Downloads go where the user says; the dialog starts where the last ones went.
    FolderDialog {
        id: downloadFolderDialog

        property var download: null  // given the chosen folder

        title: KI18n.i18nc("@title:window", "Download To")
        onAccepted: download(selectedFolder)
    }

    function chooseDownloadFolder(download) {
        downloadFolderDialog.download = download;
        downloadFolderDialog.currentFolder = appManager.downloader.folder;
        downloadFolderDialog.open();
    }

    Component {
        id: viewerPage

        ViewerPage {
            viewer: root.appManager.viewer
            viewTransform: root.appManager.viewTransform
            navigator: root.appManager.navigator
            slideshow: root.appManager.slideshow
            connection: root.appManager.connection
            tagEditor: root.appManager.tagEditor
            tagPaneLayout: root.appManager.tagPaneLayout
            tagsSearchable: root.appManager.libraryView.libraryTabShown
            onTagSearchRequested: text => {
                root.appManager.libraryView.tab = LibraryView.Tab.Library;
                root.appManager.library.search(text);
                root.showLibrary();
            }
            uploader: root.appManager.uploader
            imageActions: root.appManager.imageActions
            videoPlayer: root.appManager.videoPlayer
            onServerPageRequested: root.showServerPage()
            onLibraryRequested: root.showLibrary()
            onUploadMediaRequested: {
                root.appManager.uploadCurrentMedia();
                root.showUploadPage();
            }
            onCopyRequested: root.appManager.copyCurrentMedia()
            onDownloadRequested: root.chooseDownloadFolder(folder => root.appManager.downloadCurrentMedia(folder))
            onAlbumOverviewRequested: albumName => root.afterChangesSettled(
                                          root.appManager.tagEditor,
                                          () => root.showAlbumOverview(albumName, root.appManager.currentLibraryMediaId()))
            onDeleteRequested: root.confirmDeletion(1, () => root.appManager.deleteCurrentMedia())
            onTrashRequested: root.appManager.trashCurrentFile()
            onOpenFolderRequested: root.appManager.openCurrentMediaFolder()
            onSaveRotationRequested: root.appManager.saveCurrentRotation()
            onUploadFolderRequested: {
                root.appManager.uploadCurrentFolder();  // listed in the background, while the page opens
                root.showUploadPage();
            }
            onLeaveRequested: root.afterChangesSettled(root.appManager.tagEditor, () => root.pageStack.pop())
            Component.onCompleted: root.addTransferStatus(this)
        }
    }

    Component {
        id: welcomePage

        WelcomePage {
            connection: root.appManager.connection
            onOpenFileRequested: openFileDialog.open()
            onOpenFolderRequested: openFolderDialog.open()
            onServerPageRequested: root.showServerPage()
            onLocalServerRequested: root.pageStack.push(localServerPage)
            onLibraryRequested: root.showLibrary()
            Component.onCompleted: root.addTransferStatus(this)
        }
    }

    Component {
        id: localServerPage

        LocalServerPage {
            onConnectRequested: address => {
                root.appManager.connection.checkServer(address);
                root.pageStack.push(connectPage);
            }
        }
    }

    Component {
        id: albumOverviewPage

        AlbumOverviewPage {
            album: root.appManager.albumMedia
            libraryView: root.appManager.libraryView
            connection: root.appManager.connection
            imageActions: root.appManager.imageActions
            onMediaOpenRequested: row => {
                root.appManager.openAlbumMedia(row);
                root.showViewer();
            }
            onMediaCopyRequested: row => root.appManager.copyLibraryMedia(root.appManager.albumMedia, row)
            onMediaDownloadRequested: row => root.chooseDownloadFolder(
                                          folder => root.appManager.downloadLibraryMedia(root.appManager.albumMedia,
                                                                                         row, folder))
            onMediaFolderRequested: row => root.appManager.openLibraryMediaFolder(root.appManager.albumMedia, row)
            onMediaDeleteRequested: row => root.confirmDeletion(root.appManager.albumMedia.chosenCount(row),
                                                                () => root.appManager.albumMedia.deleteChosenMedia(row))
            onRenameRequested: renameAlbumDialog.openFor(root.appManager.albumMedia.albumName)
            Component.onCompleted: root.addTransferStatus(this)
        }
    }

    Component {
        id: libraryPage

        LibraryPage {
            library: root.appManager.library
            albums: root.appManager.albums
            libraryView: root.appManager.libraryView
            bulkTagEditor: root.appManager.bulkTagEditor
            searchSuggestions: root.appManager.searchSuggestions
            navigator: root.appManager.navigator
            connection: root.appManager.connection
            imageActions: root.appManager.imageActions
            updateCheck: root.appManager.updateCheck
            serverUpdateNotice: root.appManager.serverUpdateNotice
            onOpenFileRequested: root.leaveLibrary(() => openFileDialog.open())
            onOpenFolderRequested: root.leaveLibrary(() => openFolderDialog.open())
            onServerPageRequested: root.leaveLibrary(root.showServerPage)
            onUploadRequested: root.leaveLibrary(root.showUploadPage)
            onMediaOpenRequested: row => {
                root.appManager.openLibraryMedia(row);
                root.showViewer();
            }
            onAlbumOpenRequested: row => root.appManager.openAlbum(row)  // the viewer once its first image is there
            onAlbumOverviewRequested: name => root.leaveLibrary(() => root.showAlbumOverview(name, -1))
            onMediaCopyRequested: row => root.appManager.copyLibraryMedia(root.appManager.library, row)
            onMediaDownloadRequested: row => root.chooseDownloadFolder(
                                          folder => root.appManager.downloadLibraryMedia(root.appManager.library, row,
                                                                                         folder))
            onMediaFolderRequested: row => root.appManager.openLibraryMediaFolder(root.appManager.library, row)
            onMediaDeleteRequested: row => root.confirmDeletion(root.appManager.library.chosenCount(row),
                                                                () => root.appManager.library.deleteChosenMedia(row))
            onStopSelectingRequested: root.afterChangesSettled(root.appManager.bulkTagEditor,
                                                               () => root.appManager.library.stopSelecting())
            Component.onCompleted: root.addTransferStatus(this)
        }
    }

    Component {
        id: uploadPage

        UploadPage {
            uploader: root.appManager.uploader
            tagEditor: root.appManager.uploadTagEditor
            mediaNameFilters: root.mediaNameFilters
            onDroppedItemsUnreadable: count => root.reportUnreadableDrops(count)
        }
    }

    Component {
        id: connectPage

        ConnectPage {
            connection: root.appManager.connection
            Component.onCompleted: root.addTransferStatus(this)
        }
    }

    Component {
        id: settingsPage

        SettingsPage {
            connection: root.appManager.connection
            hiddenFilterEditor: root.appManager.hiddenFilterEditor
            libraryView: root.appManager.libraryView
            videoPlayer: root.appManager.videoPlayer
            downloader: root.appManager.downloader
            updateCheck: root.appManager.updateCheck
            onLeaveRequested: root.afterChangesSettled(root.appManager.hiddenFilterEditor, () => root.pageStack.pop())
            onLogOutRequested: root.afterChangesSettled(root.appManager.hiddenFilterEditor,
                                                        () => root.appManager.connection.logOut())
            Component.onCompleted: root.addTransferStatus(this)
        }
    }

    Connections {
        target: root.appManager.imageActions

        function onCopied(video: bool) {
            root.showPassiveNotification(video ? KI18n.i18nc("@info", "Video copied")
                                               : KI18n.i18nc("@info", "Image copied"));
        }

        function onRotationSaved() {
            root.showPassiveNotification(KI18n.i18nc("@info", "Rotation saved"));
        }

        function onMovedToTrash() {
            root.showPassiveNotification(KI18n.i18nc("@info", "Moved to the trash"));
        }

        function onFailed(message: string) {
            root.showPassiveNotification(message);
        }
    }

    Connections {
        target: root.appManager.albumMedia

        function onAlbumChangeFailed(message: string) {
            root.showPassiveNotification(message, "long");
        }
    }

    Connections {
        target: root.appManager.downloader

        function onFinished(filePaths: list<string>, failures: list<string>) {
            if (filePaths.length > 0) {
                const lastFile = filePaths[filePaths.length - 1];
                root.showPassiveNotification(
                    KI18n.i18ncp("@info", "%1 video downloaded", "%1 videos downloaded", filePaths.length), "long",
                    KI18n.i18nc("@action:button", "Open Folder"),
                    () => root.appManager.imageActions.openContainingFolder(lastFile));
            }

            if (failures.length > 0) {
                root.showPassiveNotification(
                    KI18n.i18nc("@info %1 is a list of files with the reasons", "Not downloaded: %1",
                                failures.join("; ")), "long");
            }
        }
    }

    // Not if the user went elsewhere while the album loaded.
    Connections {
        target: root.appManager

        function onAlbumOpened() {
            if (root.pageStack.currentItem instanceof LibraryPage) {
                root.showViewer();
            }
        }

        function onAlbumNotOpened(message: string) {
            root.showPassiveNotification(message);
        }

        function onDeleteFailed(message: string) {
            root.showPassiveNotification(message, "long");
        }

        // The viewer's last item was deleted or moved to the trash: back to where it was opened from
        function onNothingLeftToShow() {
            const viewer = root.pageStack.currentItem as ViewerPage;
            viewer?.leaveRequested();
        }
    }

    Connections {
        target: root.appManager.navigator

        function onFolderHasNoMedia(folderPath: string) {
            root.showPassiveNotification(KI18n.i18nc("@info %1 is a folder", "No photos or videos in %1", folderPath));
        }
    }

    // A server that does not answer keeps the library, to try again.
    Connections {
        target: root.appManager.connection

        function onStateChanged() {
            const currentPage = root.pageStack.currentItem;
            const state = root.appManager.connection.state;
            const withoutLogin = state === Connection.State.ServerFound || state === Connection.State.NoServer;
            if (state === Connection.State.LoggedIn && currentPage instanceof ConnectPage) {
                root.showLibrary();
            } else if (withoutLogin && (currentPage instanceof SettingsPage || currentPage instanceof LibraryPage)) {
                root.showWelcome();
            }
        }
    }

    // Restored afterwards, e.g. a maximized window stays maximized.
    property int visibilityBeforeImmersive: Window.Windowed
    property bool fullScreenForImmersive: false

    onImmersiveChanged: {
        if (immersive && visibility !== Window.FullScreen) {
            visibilityBeforeImmersive = visibility;
            fullScreenForImmersive = true;
            showFullScreen();
        } else if (!immersive && fullScreenForImmersive) {
            fullScreenForImmersive = false;
            visibility = visibilityBeforeImmersive;
        }
    }
}
