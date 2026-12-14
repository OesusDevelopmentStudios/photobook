// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.ki18n

// Asks before quitting while an upload or a download runs: one question for each, the upload's first. A cancel ends
// the quitting: the next close asks again.
Item {
    id: prompts

    property bool uploadRunning: false
    property bool downloadRunning: false

    property bool quitDuringUpload: false
    property bool quitDuringDownload: false

    signal quitConfirmed()  // Quit Anyway: closing again asks the next question, if there is one

    // False if a question is asked instead
    function mayQuit(): bool {
        if (uploadRunning && !quitDuringUpload) {
            runningUploadDialog.open();
            return false;
        }
        if (downloadRunning && !quitDuringDownload) {
            runningDownloadDialog.open();
            return false;
        }
        return true;
    }

    // Quitting stops an upload; leaving its page does not.
    Kirigami.PromptDialog {
        id: runningUploadDialog

        objectName: "runningUploadDialog"
        title: KI18n.i18nc("@title:window", "Upload Running")
        subtitle: KI18n.i18nc("@info", "Quitting stops the upload. The files not sent yet stay where they are.")
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: [
            Kirigami.Action {
                icon.name: "application-exit"
                text: KI18n.i18nc("@action:button", "Quit Anyway")
                onTriggered: {
                    prompts.quitDuringUpload = true;
                    runningUploadDialog.close();
                    prompts.quitConfirmed();
                }
            }
        ]
    }

    // Quitting stops the downloads; the file on its way is removed.
    Kirigami.PromptDialog {
        id: runningDownloadDialog

        objectName: "runningDownloadDialog"
        title: KI18n.i18nc("@title:window", "Download Running")
        subtitle: KI18n.i18nc("@info", "Quitting stops the download. The file not finished yet is removed.")
        standardButtons: Kirigami.Dialog.Cancel
        // Also by Esc or a click outside. Only the upload's Quit Anyway can come before this question.
        onRejected: prompts.quitDuringUpload = false
        customFooterActions: [
            Kirigami.Action {
                icon.name: "application-exit"
                text: KI18n.i18nc("@action:button", "Quit Anyway")
                onTriggered: {
                    prompts.quitDuringDownload = true;
                    runningDownloadDialog.close();
                    prompts.quitConfirmed();
                }
            }
        ]
    }
}
