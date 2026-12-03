// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The server has "rating:private" and "category:refs" saved and keeps what is saved; the page loads them on opening.
Item {
    id: root

    width: 800
    height: 700

    TestCase {
        id: testCase

        name: "SettingsPage"
        when: windowShown

        readonly property HiddenFilterEditor editor: TestServices.hiddenFilterEditor

        Component {
            id: pageComponent

            SettingsPage {
                anchors.fill: parent
                connection: TestServices.accountConnection
                hiddenFilterEditor: TestServices.hiddenFilterEditor
                libraryView: TestServices.libraryView
                videoPlayer: TestServices.videoPlayer
                downloader: TestServices.downloader
            }
        }

        // As in a narrow window
        Component {
            id: narrowPageComponent

            SettingsPage {
                width: 400
                height: 700
                connection: TestServices.accountConnection
                hiddenFilterEditor: TestServices.hiddenFilterEditor
                libraryView: TestServices.libraryView
                videoPlayer: TestServices.videoPlayer
                downloader: TestServices.downloader
            }
        }

        function initTestCase() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
        }

        // Opened at a category, laid out, with the saved filters loaded. The chips are placed side by side only after they
        // appear; until then a click on the first would reach the second, on top of it.
        function shownPage(category = "library"): SettingsPage {
            const page = createTemporaryObject(pageComponent, root, {category: category});
            tryCompare(editor, "loading", false);
            // Laid out: the sidebar has its rows, the settings their width
            tryVerify(() => findChild(page, "categoryArea").width > 0
                            && findChild(page, "settingsCategories").itemAtIndex(3) !== null);
            if (category !== "library") {
                return page;
            }

            tryCompare(findChild(page, "filterChips"), "count", 2);
            tryVerify(() => chipAt(page, 1).x > chipAt(page, 0).x);
            // The form places its fields once more after the chips came: wait until they are inside the settings.
            const area = findChild(page, "categoryArea");
            tryVerify(() => {
                const chip = chipAt(page, 1);
                return chip.mapToItem(area, chip.width, 0).x <= area.width;
            });
            return page;
        }

        function chipAt(page: SettingsPage, index: int): TagChip {
            return findChild(page, "filterChips").itemAt(index);
        }

        function shownFilters(page: SettingsPage): list<string> {
            const chips = findChild(page, "filterChips");
            const shown = [];
            for (let index = 0; index < chips.count; ++index) {
                const chip = chips.itemAt(index);
                shown.push((chip.isAdded ? "+" : chip.isRemoved ? "-" : "") + chip.text);
            }
            return shown;
        }

        function typeFilter(page: SettingsPage, text: string) {
            const field = findChild(page, "addFilter");
            field.forceActiveFocus();
            field.text = text;
            keyClick(Qt.Key_Return);
        }

        function test_showsTheSavedFilters() {
            const page = shownPage();

            compare(shownFilters(page), ["rating:private", "category:refs"]);
            verify(!findChild(page, "saveFilters").enabled, "nothing to save");
            verify(!findChild(page, "noFilters").visible);
        }

        function test_marksARemovedFilterUntilCancel() {
            const page = shownPage();

            mouseClick(chipAt(page, 0).indicator);

            compare(shownFilters(page), ["-rating:private", "category:refs"]);
            verify(findChild(page, "saveFilters").enabled);

            mouseClick(findChild(page, "cancelFilters"));

            compare(shownFilters(page), ["rating:private", "category:refs"]);
            verify(!findChild(page, "saveFilters").enabled);
        }

        function test_addsATypedFilter() {
            const page = shownPage();

            typeFilter(page, "character:*");

            compare(shownFilters(page), ["rating:private", "category:refs", "+character:*"]);
            compare(findChild(page, "addFilter").text, "", "the field empties once added");
        }

        // Unlike a namespace's row, the field adds a suggestion with its namespace.
        function test_addsASuggestionAsAWholeTag() {
            const page = shownPage();
            const field = findChild(page, "addFilter");
            field.forceActiveFocus();
            field.text = "sample";
            tryCompare(editor.suggestions, "count", 1);

            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Return);

            compare(shownFilters(page), ["rating:private", "category:refs", "+character:sample_hero"]);
        }

        function test_saysWhyAFilterIsRefused() {
            const page = shownPage();

            typeFilter(page, "-rating:private");

            verify(findChild(page, "errorMessage").visible);
            compare(shownFilters(page), ["rating:private", "category:refs"]);
            compare(findChild(page, "addFilter").text, "-rating:private", "kept, to correct");
        }

        function test_savesTheChanges() {
            const page = shownPage();
            mouseClick(chipAt(page, 1).indicator);
            typeFilter(page, "character:*");

            mouseClick(findChild(page, "saveFilters"));

            tryCompare(editor, "saving", false);
            compare(shownFilters(page), ["rating:private", "character:*"]);
            verify(!findChild(page, "saveFilters").enabled, "nothing left to save");
        }

        // As Kirigami sends it, e.g. for the toolbar's back button
        function requestBack(page: SettingsPage): bool {
            const event = {accepted: false};
            page.backRequested(event);
            return event.accepted;
        }

        function test_goesBackWithoutChanges() {
            const page = shownPage();
            const leaveRequested = createTemporaryObject(spyComponent, testCase, {target: page,
                                                                                  signalName: "leaveRequested"});

            verify(!requestBack(page), "Kirigami goes back");
            compare(leaveRequested.count, 0);
        }

        function test_staysWithUnsavedChanges() {
            const page = shownPage();
            const leaveRequested = createTemporaryObject(spyComponent, testCase, {target: page,
                                                                                  signalName: "leaveRequested"});
            findChild(page, "addFilter").text = "character:*";  // typed, not added: a change too

            verify(requestBack(page), "the page stays");
            compare(leaveRequested.count, 1);
        }

        function test_leavesLoggingOutToTheWindow() {
            const page = shownPage("account");
            const logOutRequested = createTemporaryObject(spyComponent, testCase, {target: page,
                                                                                   signalName: "logOutRequested"});

            mouseClick(findChild(page, "logOut"));

            compare(logOutRequested.count, 1);
            compare(TestServices.accountConnection.state, Connection.State.LoggedIn);
        }

        // In the middle of the category's scroll area. Waits for the layout to settle: a scroll bar may come and go.
        function verifyInTheMiddle(item: Item, page: SettingsPage) {
            const flickable = findChild(page, "categoryArea");
            const offMiddle = () => item.mapToItem(page, item.width / 2, 0).x
                                    - flickable.mapToItem(page, flickable.width / 2, 0).x;
            tryVerify(() => Math.abs(offMiddle()) < 1, 5000, item.objectName + " is not in the middle");
        }

        function test_startsVideosMutedWhenAsked() {
            const page = shownPage("viewer");
            const startMuted = findChild(page, "startVideosMuted");
            verify(!startMuted.checked);

            mouseClick(startMuted);

            verify(TestServices.videoPlayer.startMuted);
            TestServices.videoPlayer.startMuted = false;
            verify(!startMuted.checked);
        }

        function test_putsLogOutInTheMiddle() {
            const page = shownPage("account");

            verifyInTheMiddle(findChild(page, "logOut"), page);
        }

        // Not clicked: that would open the test machine's browser.
        function test_offersTheWebAdminToEveryAccount() {
            const page = shownPage("server");
            const button = findChild(page, "openWebAdmin");

            verify(button.visible && button.enabled);
            verifyInTheMiddle(button, page);
            verify(String(TestServices.accountConnection.webAdminUrl).endsWith("/admin/login"));
        }

        Component {
            id: spyComponent

            SignalSpy {}
        }

        // The folder a download's dialog starts in; chosen in a folder dialog, which a test cannot click through
        function test_showsTheDownloadFolder() {
            const page = shownPage();
            const shown = findChild(page, "downloadFolder");
            verify(findChild(page, "chooseDownloadFolder").visible);

            TestServices.downloader.folder = TestServices.sampleFolder;

            compare(shown.text, TestServices.downloader.folderPath);
            verify(shown.text.endsWith("holiday"));
        }

        // As the video controls' menu sets it
        function test_choosesHowVideosAreFramed() {
            const page = shownPage("viewer");
            const framing = findChild(page, "videoFraming");
            compare(framing.currentText, "Fit");

            TestServices.videoPlayer.fit = VideoPlayer.VideoFit.Fill;
            compare(framing.currentText, "Fill");

            framing.popup.open();
            tryVerify(() => framing.popup.opened && framing.popup.contentItem.itemAtIndex(0) !== null);
            mouseClick(framing.popup.contentItem.itemAtIndex(0));
            compare(TestServices.videoPlayer.fit, VideoPlayer.VideoFit.ActualSize);
            compare(framing.currentText, "Original Size");
            tryVerify(() => !framing.popup.visible);

            TestServices.videoPlayer.fit = VideoPlayer.VideoFit.Fit;  // e.g. from the video controls meanwhile
            compare(framing.currentText, "Fit");
        }

        // The shown tabs and the framing are remembered in the settings the tests share.
        function cleanup() {
            TestServices.videoPlayer.fit = VideoPlayer.VideoFit.Fit;
            TestServices.libraryView.libraryTabShown = true;
            TestServices.libraryView.albumsTabShown = true;
        }

        function test_hidesALibraryTab() {
            const page = shownPage();
            const albums = findChild(page, "showAlbumsTab");
            verify(albums.checked);

            mouseClick(albums);

            verify(!TestServices.libraryView.albumsTabShown);
            compare(TestServices.libraryView.tab, LibraryView.Tab.Library);
        }

        // The last tab shown cannot be switched off: the library page would be empty.
        function test_keepsOneTabShown() {
            const page = shownPage();
            const library = findChild(page, "showLibraryTab");
            const albums = findChild(page, "showAlbumsTab");

            mouseClick(albums);

            verify(!library.enabled, "the last one shown");
            mouseClick(library);
            verify(TestServices.libraryView.libraryTabShown);

            mouseClick(albums);

            verify(TestServices.libraryView.albumsTabShown);
            verify(library.enabled && albums.enabled);
        }

        function test_listsTheCategories() {
            const page = shownPage("account");
            const list = findChild(page, "settingsCategories");

            tryCompare(list, "count", 4);
            compare([0, 1, 2, 3].map(index => list.itemAtIndex(index).text), ["Account", "Server", "Library", "Viewer"]);
            verify(list.itemAtIndex(0).highlighted);
            compare(findChild(page, "categoryHeading").text, "Account");
        }

        function test_aClickShowsItsCategory() {
            const page = shownPage("account");

            mouseClick(findChild(page, "category_viewer"));

            compare(page.category, "viewer");
            verify(findChild(page, "startVideosMuted").visible);
            verify(!findChild(page, "logOut").visible);
            compare(findChild(page, "categoryHeading").text, "Viewer");
        }

        // Each setting shows in its category only.
        function test_everySettingIsInItsCategory_data() {
            return [
                {tag: "log out", setting: "logOut", category: "account"},
                {tag: "server address", setting: "serverAddress", category: "server"},
                {tag: "web admin", setting: "openWebAdmin", category: "server"},
                {tag: "library tab", setting: "showLibraryTab", category: "library"},
                {tag: "albums tab", setting: "showAlbumsTab", category: "library"},
                {tag: "hidden filters", setting: "addFilter", category: "library"},
                {tag: "start muted", setting: "startVideosMuted", category: "viewer"},
                {tag: "download folder", setting: "chooseDownloadFolder", category: "library"},
                {tag: "framing", setting: "videoFraming", category: "viewer"},
            ];
        }

        function test_everySettingIsInItsCategory(data) {
            const page = shownPage("account");

            for (const category of ["account", "server", "library", "viewer"]) {
                page.category = category;
                compare(findChild(page, data.setting).visible, category === data.category, category);
            }
        }

        // The list fills the page; a category opens instead of it, and Back returns to the list.
        function test_aNarrowWindowShowsTheListFirst() {
            const page = createTemporaryObject(narrowPageComponent, root);
            const list = findChild(page, "settingsCategories");
            verify(page.narrow);
            tryVerify(() => list.visible && list.itemAtIndex(1) !== null);
            verify(!findChild(page, "categoryArea").visible);
            verify(!list.itemAtIndex(0).highlighted);

            mouseClick(list.itemAtIndex(1));

            verify(findChild(page, "categoryArea").visible);
            verify(!list.visible);
            compare(page.title, "Server");
            verify(findChild(page, "openWebAdmin").visible);
            verify(!findChild(page, "categoryHeading").visible);  // the title says it

            verify(requestBack(page), "back to the list, not out of Settings");

            verify(list.visible);
            compare(page.title, "Settings");
            verify(!requestBack(page), "then out of Settings");
        }

        // Unsaved filter changes stay while another category is shown; leaving still asks.
        function test_keepsUnsavedChangesAcrossCategories() {
            const page = shownPage();
            const leaveRequested = createTemporaryObject(spyComponent, testCase, {target: page,
                                                                                  signalName: "leaveRequested"});
            typeFilter(page, "character:*");

            page.category = "viewer";
            page.category = "library";

            compare(shownFilters(page), ["rating:private", "category:refs", "+character:*"]);
            verify(requestBack(page));
            compare(leaveRequested.count, 1);
            mouseClick(findChild(page, "cancelFilters"));
        }

        function test_showsWhenNoFiltersAreHidden() {
            const page = shownPage();
            mouseClick(chipAt(page, 0).indicator);
            mouseClick(chipAt(page, 1).indicator);
            mouseClick(findChild(page, "saveFilters"));

            tryCompare(findChild(page, "noFilters"), "visible", true);
        }
    }
}
