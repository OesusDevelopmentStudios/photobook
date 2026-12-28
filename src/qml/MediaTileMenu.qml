// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.ki18n

// The right-click menu of a library tile, in the library and in an album: one for the whole grid. Open and Copy act
// on the clicked tile; Download, Remove from Album and Delete on the selection if there is one; Link as Variants needs one.
Components.ConvergentContextMenu {
    id: menu

    required property Library library
    required property Connection connection
    required property MediaActions mediaActions
    property bool inAlbum: false  // the Album Overview: Remove from Album

    property int row: -1
    property bool isVideo: false
    property int videoCount: 0  // what Download takes
    property int chosenCount: 0  // what Link as Variants, Remove from Album and Delete take

    signal openRequested(int row)
    signal copyRequested(int row)
    signal downloadRequested(int row)
    signal folderRequested(int row)
    signal removeFromAlbumRequested(int row)
    signal deleteRequested(int row)

    function popupFor(tileRow: int, tileIsVideo: bool) {
        row = tileRow;
        isVideo = tileIsVideo;
        videoCount = library.chosenVideoCount(tileRow);
        chosenCount = library.chosenCount(tileRow);
        popup();
    }

    // While selecting, a click only selects; an item opens once done.
    Kirigami.Action {
        icon.name: "document-open"
        text: KI18n.i18nc("@action:inmenu", "Open")
        visible: !menu.library.selecting
        onTriggered: menu.openRequested(menu.row)
    }

    // A video only from a server on this computer: from another one it is downloaded instead.
    Kirigami.Action {
        icon.name: "edit-copy"
        text: menu.isVideo ? KI18n.i18nc("@action:inmenu", "Copy Video") : KI18n.i18nc("@action:inmenu", "Copy Image")
        visible: !menu.isVideo || menu.connection.localLibraryDir.length > 0
        enabled: !menu.mediaActions.busy
        onTriggered: menu.copyRequested(menu.row)
    }

    Kirigami.Action {
        icon.name: "download"
        text: menu.videoCount > 1
              ? KI18n.i18ncp("@action:inmenu", "Download %1 Video…", "Download %1 Videos…", menu.videoCount)
              : KI18n.i18nc("@action:inmenu", "Download…")
        visible: menu.videoCount > 0 && menu.connection.localLibraryDir.length === 0
        onTriggered: menu.downloadRequested(menu.row)
    }

    // A library file is only reachable when the server runs on this computer.
    Kirigami.Action {
        icon.name: "document-open-folder"
        text: KI18n.i18nc("@action:inmenu", "Open Containing Folder")
        visible: menu.connection.localLibraryDir.length > 0
        onTriggered: menu.folderRequested(menu.row)
    }

    // Why the next ones are disabled
    Kirigami.Action {
        icon.name: "dialog-information"
        text: KI18n.i18nc("@info:inmenu %1 is the most files", "At most %1 files at once",
                          menu.library.maximumChangedItems)
        visible: menu.library.tooManySelected
        enabled: false
    }

    // The first of them in the grid shows for all afterwards.
    Kirigami.Action {
        icon.name: "link"
        text: KI18n.i18ncp("@action:inmenu", "Link %1 File as Variants", "Link %1 Files as Variants", menu.chosenCount)
        visible: menu.chosenCount > 1
        enabled: !menu.library.linking && !menu.library.tooManySelected
        onTriggered: menu.library.linkSelected()
    }

    Kirigami.Action {
        icon.name: "list-remove"
        text: menu.chosenCount > 1
              ? KI18n.i18ncp("@action:inmenu", "Remove %1 File from Album…", "Remove %1 Files from Album…",
                             menu.chosenCount)
              : KI18n.i18nc("@action:inmenu", "Remove from Album…")
        visible: menu.inAlbum
        enabled: !menu.library.changingAlbum && !menu.library.tooManySelected
        onTriggered: menu.removeFromAlbumRequested(menu.row)
    }

    Kirigami.Action {
        separator: true
        visible: menu.connection.mayDeleteMedia
    }

    // For a user an admin allowed to
    Kirigami.Action {
        icon.name: "edit-delete"
        text: menu.chosenCount > 1
              ? KI18n.i18ncp("@action:inmenu", "Delete %1 File…", "Delete %1 Files…", menu.chosenCount)
              : KI18n.i18nc("@action:inmenu", "Delete…")
        visible: menu.connection.mayDeleteMedia
        enabled: !menu.library.deleting && !menu.library.tooManySelected
        onTriggered: menu.deleteRequested(menu.row)
    }
}
