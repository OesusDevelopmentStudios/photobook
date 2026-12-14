// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook

Item {
    id: root

    width: 800
    height: 600

    TestCase {
        name: "TransferQuitPrompts"
        when: windowShown

        Component {
            id: promptsComponent

            TransferQuitPrompts {
                anchors.fill: parent
            }
        }

        SignalSpy {
            id: confirmations

            signalName: "quitConfirmed"
        }

        function prompts(uploadRunning: bool, downloadRunning: bool): TransferQuitPrompts {
            const prompts = createTemporaryObject(promptsComponent, root,
                                                  {uploadRunning: uploadRunning, downloadRunning: downloadRunning});
            confirmations.target = prompts;
            confirmations.clear();
            return prompts;
        }

        // Asked, as the window's closing does, and the question that opened for it
        function askedQuestion(prompts: TransferQuitPrompts, objectName: string): var {
            verify(!prompts.mayQuit());
            const dialog = findChild(prompts, objectName);
            tryCompare(dialog, "opened", true);
            return dialog;
        }

        function quitAnyway(dialog) {
            dialog.customFooterActions[0].trigger();
            tryCompare(dialog, "opened", false);
        }

        function test_quitsWhenNothingRuns() {
            const quiet = prompts(false, false);

            verify(quiet.mayQuit());
            verify(!findChild(quiet, "runningUploadDialog").opened);
        }

        function test_asksForTheUploadThenTheDownload() {
            const both = prompts(true, true);

            quitAnyway(askedQuestion(both, "runningUploadDialog"));
            compare(confirmations.count, 1);
            quitAnyway(askedQuestion(both, "runningDownloadDialog"));

            compare(confirmations.count, 2);
            verify(both.mayQuit());
        }

        function test_asksAgainAfterACancel_data() {
            return [
                {tag: "cancel button", cancel: dialog => dialog.reject()},
                {tag: "escape", cancel: () => keyClick(Qt.Key_Escape)},
                {tag: "click outside", cancel: () => mouseClick(root, 5, 5)},
            ];
        }

        // Quit Anyway for the upload, then Cancel for the download: a later close asks about the upload again.
        function test_asksAgainAfterACancel(data) {
            const both = prompts(true, true);
            quitAnyway(askedQuestion(both, "runningUploadDialog"));
            const downloadQuestion = askedQuestion(both, "runningDownloadDialog");

            data.cancel(downloadQuestion);
            tryCompare(downloadQuestion, "opened", false);
            both.downloadRunning = false;  // finished meanwhile

            askedQuestion(both, "runningUploadDialog");
            compare(confirmations.count, 1);
        }
    }
}
