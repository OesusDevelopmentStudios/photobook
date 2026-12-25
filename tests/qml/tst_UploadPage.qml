// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The connection is not logged in, so every file fails.
Item {
    id: root

    // Room for the whole page, so the buttons at its bottom can be clicked without scrolling
    width: 800
    height: 700

    TestCase {
        id: testCase

        name: "UploadPage"
        when: windowShown

        Component {
            id: pageComponent

            UploadPage {
                anchors.fill: parent
                uploader: TestServices.uploader
                tagEditor: TestServices.uploadTagEditor
                mediaNameFilters: []
            }
        }

        Component {
            id: unreadableSpyComponent

            SignalSpy {
                signalName: "droppedItemsUnreadable"
            }
        }

        function init() {
            failOnWarning(/Binding loop/);
            TestServices.uploader.clear();
            TestServices.uploader.dismissOutcome();
            TestServices.uploader.moveOriginalsToTrash = false;
        }

        function shownPage(): UploadPage {
            return createTemporaryObject(pageComponent, root);
        }

        // The list lays out its rows after the model changes: until then a new row has none, and a removed one
        // still answers for its old place (with index -1).
        function rowAt(list: ListView, index: int): Item {
            tryVerify(() => list.itemAtIndex(index)?.index === index);
            return list.itemAtIndex(index);
        }

        function test_listsTheChosenFiles() {
            const page = shownPage();

            TestServices.uploader.addFiles([TestServices.sampleFile("beach.jpg"),
                                            TestServices.sampleFile("day2/sunset.jpg")]);

            const list = findChild(page, "fileList");
            tryCompare(list, "count", 2);
            compare(rowAt(list, 0).fileName, "beach.jpg");
            compare(findChild(page, "fileCount").text, "2 files");
        }

        function test_takesAFileOffTheList() {
            const page = shownPage();
            TestServices.uploader.addFiles([TestServices.sampleFile("beach.jpg"),
                                            TestServices.sampleFile("day2/sunset.jpg")]);
            const list = findChild(page, "fileList");
            tryCompare(list, "count", 2);

            mouseClick(findChild(rowAt(list, 0), "removeFile"));

            tryCompare(list, "count", 1);
            compare(rowAt(list, 0).fileName, "sunset.jpg");
        }

        function test_clearsTheList() {
            const page = shownPage();
            const clearList = findChild(page, "clearList");
            verify(!clearList.enabled, "nothing to clear");
            TestServices.uploader.addFiles([TestServices.sampleFile("beach.jpg"),
                                            TestServices.sampleFile("day2/sunset.jpg")]);

            mouseClick(clearList);

            compare(TestServices.uploader.count, 0);
            verify(findChild(page, "emptyPlaceholder").visible);
            verify(!clearList.enabled);
        }

        function test_addsSubfoldersOnlyWhenTicked() {
            const page = shownPage();

            page.addFolder(TestServices.sampleFolder);
            tryCompare(TestServices.uploader, "findingFiles", false);
            compare(TestServices.uploader.count, 1);

            mouseClick(findChild(page, "includeSubfolders"));
            page.addFolder(TestServices.sampleFolder);
            tryCompare(TestServices.uploader, "count", 2);  // the subfolder's image; beach.jpg was listed already
        }

        // A drop takes folders as Add Folder does, with the page's subfolder choice; what cannot be read is reported.
        function test_takesDroppedFilesAndFolders() {
            const page = shownPage();
            const unreadable = createTemporaryObject(unreadableSpyComponent, root, {target: page});
            mouseClick(findChild(page, "includeSubfolders"));
            verify(findChild(page, "fileDrop").enabled);

            page.takeDrop([TestServices.sampleFolder, "file:///run/user/1000/doc/a1b2c3/lake.jpg",
                           "https://example.org/lake.jpg"]);

            tryCompare(TestServices.uploader, "count", 2);  // beach.jpg and the subfolder's sunset.jpg
            compare(unreadable.count, 1);
            compare(unreadable.signalArguments[0][0], 2);
        }

        function test_startsOnlyWithFilesWaiting() {
            const page = shownPage();
            const start = findChild(page, "startUpload");
            verify(!start.enabled);

            TestServices.uploader.addFiles([TestServices.sampleFile("beach.jpg")]);

            verify(start.enabled);
        }

        function test_tellsHowTheFilesWent() {
            const page = shownPage();
            TestServices.uploader.addFiles([TestServices.sampleFile("beach.jpg"),
                                            TestServices.sampleFile("day2/sunset.jpg")]);

            mouseClick(findChild(page, "startUpload"));

            tryCompare(TestServices.uploader, "running", false);
            const outcome = findChild(page, "outcome");
            verify(outcome.visible);
            compare(outcome.text, "2 failed");
            verify(!findChild(page, "summary").visible, "the message tells it now");
            compare(findChild(page, "fileList").count, 2);
            verify(findChild(page, "startUpload").enabled, "to try them again");
            verify(!findChild(page, "cancelUpload").enabled);
        }

        function test_closesTheOutcome() {
            const page = shownPage();
            TestServices.uploader.addFiles([TestServices.sampleFile("beach.jpg")]);
            mouseClick(findChild(page, "startUpload"));
            tryCompare(TestServices.uploader, "hasOutcome", true);

            TestServices.uploader.dismissOutcome();  // what the message's close button does

            verify(!findChild(page, "outcome").visible);
        }

        function test_scrollsInASmallWindow() {
            const small = createTemporaryQmlObject("import QtQuick; Item { width: 360; height: 260 }", root);
            const page = createTemporaryObject(pageComponent, small);
            const frame = findChild(page, "fileListFrame");
            const placeholder = findChild(page, "emptyPlaceholder");

            tryVerify(() => placeholder.implicitHeight <= frame.height, 1000,
                      "the empty list's placeholder sticks out of its frame");
            tryVerify(() => lastButtonReachable(page), 1000, "the page cannot be scrolled to its last buttons");
        }

        // Scrolled to its end (if it can scroll), the page shows its last button.
        function lastButtonReachable(page: UploadPage): bool {
            const flickable = findChild(page, "pageScroll")?.contentItem;
            if (flickable) {
                flickable.contentX = Math.max(0, flickable.contentWidth - flickable.width);
                flickable.contentY = Math.max(0, flickable.contentHeight - flickable.height);
            }
            const cancel = findChild(page, "cancelUpload");
            const corner = cancel.mapToItem(page, cancel.width, cancel.height);
            return corner.x <= page.width && corner.y <= page.height;
        }

        // As in the tag pane: after '@' the owners
        function test_suggestsOwnersForTheUploadsTags() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
            const page = createTemporaryObject(pageComponent, root, {tagEditor: TestServices.accountUploadTagEditor});
            const field = findChild(page, "tagField_general");
            mouseClick(field);
            for (const character of "hero@") {
                keyClick(character);
            }
            const suggestions = findChild(field, "tagSuggestionList");
            tryVerify(() => suggestions.itemAtIndex(0) !== null);

            compare(findChild(suggestions.itemAtIndex(0), "suggestionOwner").text, "(sample_studio)");
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Return);

            tryVerify(() => findChild(page, "chip_general:hero@sample_studio") !== null);
            TestServices.accountUploadTagEditor.clear();
        }

        function test_choosesToMoveTheOriginalsToTheTrash() {
            const page = shownPage();
            const moveToTrash = findChild(page, "moveToTrash");
            verify(!moveToTrash.checked);

            mouseClick(moveToTrash);

            verify(TestServices.uploader.moveOriginalsToTrash);
        }

        function test_choosesToLinkTheFilesAsVariants() {
            const page = shownPage();
            const linkAsVariants = findChild(page, "linkAsVariants");
            verify(!linkAsVariants.checked);

            mouseClick(linkAsVariants);

            verify(TestServices.uploader.linkAsVariants);
            TestServices.uploader.linkAsVariants = false;
            verify(!linkAsVariants.checked);
        }
    }
}
