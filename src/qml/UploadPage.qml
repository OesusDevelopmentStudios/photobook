// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n

Kirigami.Page {
    id: page

    required property Uploader uploader
    required property UploadTagEditor tagEditor
    required property list<string> mediaNameFilters

    property bool cancelling: false  // the file being sent goes on; the rest waits

    signal droppedItemsUnreadable(int count)  // the window says so

    title: KI18n.i18nc("@title", "Upload")

    Component.onCompleted: tagEditor.load()  // the rows need the server's namespaces

    Connections {
        target: page.uploader

        function onRunningChanged() {
            if (!page.uploader.running) {
                page.cancelling = false;
            }
        }

        // The uploader started afresh after every file made it, so the page's own option does too.
        function onFinished() {
            if (page.uploader.count === 0) {
                includeSubfoldersBox.checked = false;
            }
        }
    }

    function addFolder(folderUrl: url) {
        uploader.addFolder(folderUrl, includeSubfoldersBox.checked);
    }

    // Dropped files and folders join the list as Add Files and Add Folder add them.
    function takeDrop(urls: list<url>) {
        const unreadable = uploader.addDropped(urls, includeSubfoldersBox.checked);
        if (unreadable > 0) {
            droppedItemsUnreadable(unreadable);
        }
    }

    function stateText(fileState: int): string {
        switch (fileState) {
        case Uploader.FileState.Uploading:
            return KI18n.i18nc("@info:status of a file", "Uploading…");
        case Uploader.FileState.Uploaded:
            return KI18n.i18nc("@info:status of a file", "Uploaded");
        case Uploader.FileState.AlreadyThere:
            return KI18n.i18nc("@info:status of a file", "Already on the server");
        case Uploader.FileState.Failed:
            return KI18n.i18nc("@info:status of a file", "Failed");
        }
        return KI18n.i18nc("@info:status of a file", "Waiting");
    }

    function summaryText(uploaded: int, alreadyThere: int, failed: int): string {
        const parts = [];
        if (uploaded > 0) {
            parts.push(KI18n.i18ncp("@info", "%1 uploaded", "%1 uploaded", uploaded));
        }
        if (alreadyThere > 0) {
            parts.push(KI18n.i18ncp("@info", "%1 already on the server", "%1 already on the server", alreadyThere));
        }
        if (failed > 0) {
            parts.push(KI18n.i18ncp("@info", "%1 failed", "%1 failed", failed));
        }
        return parts.join(KI18n.i18nc("@info Between the parts of a list", ", "));
    }

    // Scrolls as a whole when the window is too small for all of it, so nothing overlaps.
    Controls.ScrollView {
        id: pageScroll

        objectName: "pageScroll"
        anchors.fill: parent
        contentWidth: pageContent.width
        contentHeight: pageContent.height

        ColumnLayout {
            id: pageContent

            width: Math.max(pageScroll.availableWidth, implicitWidth)
            height: Math.max(pageScroll.availableHeight, implicitHeight)
            spacing: Kirigami.Units.largeSpacing

            Kirigami.InlineMessage {
                objectName: "outcome"
                Layout.fillWidth: true
                visible: page.uploader.hasOutcome
                type: page.uploader.outcomeFailed > 0 ? Kirigami.MessageType.Warning : Kirigami.MessageType.Positive
                text: page.uploader.outcomeFailed > 0
                      ? KI18n.i18nc("@info %1 is how the files went", "%1. The files that failed are still listed: "
                                    + "Start Upload tries them again.",
                                    page.summaryText(page.uploader.outcomeUploaded, page.uploader.outcomeAlreadyThere,
                                                     page.uploader.outcomeFailed))
                      : page.summaryText(page.uploader.outcomeUploaded, page.uploader.outcomeAlreadyThere, 0)
                actions: [
                    Kirigami.Action {
                        icon.name: "dialog-close"
                        text: KI18n.i18nc("@action:button", "Close")
                        displayHint: Kirigami.DisplayHint.IconOnly
                        onTriggered: page.uploader.dismissOutcome()
                    }
                ]
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Controls.Button {
                    icon.name: "list-add"
                    text: KI18n.i18nc("@action:button", "Add Files…")
                    enabled: !page.uploader.running
                    onClicked: filesDialog.open()
                }

                Controls.Button {
                    icon.name: "folder-add"
                    text: KI18n.i18nc("@action:button", "Add Folder…")
                    enabled: !page.uploader.running
                    onClicked: folderDialog.open()
                }

                Controls.Button {
                    objectName: "clearList"
                    icon.name: "edit-clear-list"
                    text: KI18n.i18nc("@action:button", "Clear List")
                    enabled: !page.uploader.running && page.uploader.count > 0
                    onClicked: page.uploader.clear()
                }

                Controls.CheckBox {
                    id: includeSubfoldersBox

                    objectName: "includeSubfolders"
                    text: KI18n.i18nc("@option:check", "Include subfolders")
                    enabled: !page.uploader.running
                }

                Item {
                    Layout.fillWidth: true
                }

                Controls.BusyIndicator {
                    Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
                    Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
                    running: page.uploader.findingFiles
                    visible: running
                }

                Controls.Label {
                    objectName: "fileCount"
                    text: KI18n.i18ncp("@info", "%1 file", "%1 files", page.uploader.count)
                }
            }

            Rectangle {
                objectName: "fileListFrame"
                Layout.fillWidth: true
                Layout.fillHeight: true
                // Room for the placeholder; rows scroll in the list itself.
                Layout.minimumHeight: emptyPlaceholder.implicitHeight + Kirigami.Units.largeSpacing * 2
                clip: true
                Kirigami.Theme.colorSet: Kirigami.Theme.View
                Kirigami.Theme.inherit: false
                color: Kirigami.Theme.backgroundColor
                border.color: fileDrop.containsDrag ? Kirigami.Theme.highlightColor
                                                    : Kirigami.ColorUtils.linearInterpolation(
                                                          Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.2)
                border.width: fileDrop.containsDrag ? 2 : 1

                DropArea {
                    id: fileDrop

                    objectName: "fileDrop"
                    anchors.fill: parent
                    keys: ["text/uri-list"]
                    enabled: !page.uploader.running
                    onDropped: drop => {
                        page.takeDrop(drop.urls);
                        drop.accept(Qt.CopyAction);
                    }
                }

                ListView {
                    id: fileList

                    objectName: "fileList"
                    anchors.fill: parent
                    anchors.margins: 1  // inside the border
                    model: page.uploader
                    clip: true

                    Controls.ScrollBar.vertical: Controls.ScrollBar {}

                    delegate: Controls.ItemDelegate {
                        id: fileRow

                        required property int index
                        required property string fileName
                        required property string folder
                        required property int fileState
                        required property string message

                        width: ListView.view.width
                        down: false  // a row is not a button
                        hoverEnabled: false

                        contentItem: RowLayout {
                            spacing: Kirigami.Units.largeSpacing

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0

                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: fileRow.fileName
                                    elide: Text.ElideMiddle
                                }

                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: fileRow.folder
                                    elide: Text.ElideMiddle
                                    font: Kirigami.Theme.smallFont
                                    color: Kirigami.Theme.disabledTextColor
                                }

                                Controls.Label {
                                    Layout.fillWidth: true
                                    visible: text.length > 0
                                    text: fileRow.message
                                    wrapMode: Text.Wrap
                                    font: Kirigami.Theme.smallFont
                                    color: fileRow.fileState === Uploader.FileState.Failed
                                           ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.neutralTextColor
                                }
                            }

                            Controls.BusyIndicator {
                                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                                running: fileRow.fileState === Uploader.FileState.Uploading
                                visible: running
                            }

                            Kirigami.Icon {
                                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                                visible: source !== ""
                                source: {
                                    switch (fileRow.fileState) {
                                    case Uploader.FileState.Uploaded:
                                    case Uploader.FileState.AlreadyThere:
                                        return "checkmark";
                                    case Uploader.FileState.Failed:
                                        return "dialog-error";
                                    }
                                    return "";
                                }
                            }

                            Controls.Label {
                                text: page.stateText(fileRow.fileState)
                            }

                            Controls.ToolButton {
                                objectName: "removeFile"
                                icon.name: "list-remove"
                                text: KI18n.i18nc("@action:button", "Remove from List")
                                display: Controls.AbstractButton.IconOnly
                                enabled: !page.uploader.running
                                onClicked: page.uploader.removeFile(fileRow.index)

                                Controls.ToolTip.text: text
                                Controls.ToolTip.visible: hovered
                                Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                            }
                        }
                    }
                }

                Kirigami.PlaceholderMessage {
                    id: emptyPlaceholder

                    objectName: "emptyPlaceholder"
                    anchors.centerIn: parent
                    width: parent.width - Kirigami.Units.gridUnit * 4
                    visible: page.uploader.count === 0 && !page.uploader.findingFiles
                    icon.name: "cloud-upload"
                    text: KI18n.i18nc("@info:placeholder", "No files to upload yet")
                    explanation: KI18n.i18nc("@info:placeholder",
                                             "Add files, or a folder of photos and videos, or drop them here.")
                }
            }

            Kirigami.Heading {
                level: 4
                text: KI18n.i18nc("@title:group", "Tags for every file")
            }

            Repeater {
                model: page.tagEditor.namespaceRows

                delegate: RowLayout {
                    id: namespaceRow

                    required property string namespaceName
                    required property bool dropdown
                    required property bool fixedValues
                    required property bool keepable
                    required property var options
                    required property string value
                    required property bool changed
                    required property var tags

                    Layout.fillWidth: true
                    spacing: Kirigami.Units.largeSpacing

                    Controls.Label {
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 7
                        Layout.preferredHeight: Math.max(implicitHeight, rowContent.firstLineHeight)
                        Layout.alignment: Qt.AlignTop
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        text: namespaceRow.namespaceName + ":"
                        color: Kirigami.Theme.disabledTextColor
                        elide: Text.ElideRight
                    }

                    TagRowContent {
                        id: rowContent

                        Layout.fillWidth: true
                        editor: page.tagEditor
                        namespaceName: namespaceRow.namespaceName
                        dropdown: namespaceRow.dropdown
                        fixedValues: namespaceRow.fixedValues
                        keepable: namespaceRow.keepable
                        options: namespaceRow.options
                        value: namespaceRow.value
                        changed: namespaceRow.changed
                        tags: namespaceRow.tags
                    }
                }
            }

            Kirigami.InlineMessage {
                Layout.fillWidth: true
                visible: text.length > 0
                type: Kirigami.MessageType.Error
                text: page.tagEditor.errorMessage
            }

            Controls.CheckBox {
                objectName: "moveToTrash"
                text: KI18n.i18nc("@option:check", "Move the originals to the trash once the server has them")
                checked: page.uploader.moveOriginalsToTrash
                enabled: !page.uploader.running
                onToggled: page.uploader.moveOriginalsToTrash = checked
            }

            // By the bytes sent, so that a large file moves it too
            ColumnLayout {
                Layout.fillWidth: true
                visible: page.uploader.running
                spacing: Kirigami.Units.smallSpacing

                Controls.Label {
                    objectName: "uploadingFile"
                    Layout.fillWidth: true
                    text: KI18n.i18nc("@info %1 and %2 are numbers, %3 a file name", "Uploading %1 of %2 · %3",
                                      Math.min(page.uploader.filesDoneInRun + 1, page.uploader.filesInRun),
                                      page.uploader.filesInRun, page.uploader.currentFileName)
                    elide: Text.ElideMiddle
                }

                Controls.ProgressBar {
                    objectName: "uploadProgress"
                    Layout.fillWidth: true
                    from: 0
                    to: 1
                    value: page.uploader.runProgress
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                // While sending; afterwards the message at the top tells it.
                Controls.Label {
                    objectName: "summary"
                    Layout.fillWidth: true
                    visible: page.uploader.running
                    text: page.summaryText(page.uploader.uploadedCount, page.uploader.alreadyThereCount,
                                           page.uploader.failedCount)
                    elide: Text.ElideRight
                }

                Item {
                    Layout.fillWidth: true
                    visible: !page.uploader.running  // keeps the buttons at the right
                }

                Controls.Button {
                    objectName: "startUpload"
                    icon.name: "cloud-upload"
                    text: KI18n.i18nc("@action:button", "Start Upload")
                    // Not while a folder is still being listed: its files would wait for the next upload.
                    enabled: !page.uploader.running && !page.uploader.findingFiles && page.uploader.waitingCount > 0
                    onClicked: page.uploader.start()  // a refused tag keeps it from starting; the message says why
                }

                Controls.Button {
                    objectName: "cancelUpload"
                    icon.name: "dialog-cancel"
                    text: page.cancelling ? KI18n.i18nc("@action:button", "Cancelling…")
                                          : KI18n.i18nc("@action:button Stop the upload", "Cancel")
                    enabled: page.uploader.running && !page.cancelling
                    onClicked: {
                        page.cancelling = true;
                        page.uploader.cancel();
                    }

                    Controls.ToolTip.text: KI18n.i18nc("@info:tooltip", "Stop after the file being sent")
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                }
            }
        }
    }

    FileDialog {
        id: filesDialog

        title: KI18n.i18nc("@title:window", "Add Files to Upload")
        fileMode: FileDialog.OpenFiles
        nameFilters: page.mediaNameFilters
        onAccepted: page.uploader.addFiles(selectedFiles)
    }

    FolderDialog {
        id: folderDialog

        title: KI18n.i18nc("@title:window", "Add Folder to Upload")
        onAccepted: page.addFolder(selectedFolder)
    }
}
