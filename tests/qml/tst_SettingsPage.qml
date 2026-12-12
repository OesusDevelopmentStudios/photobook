// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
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
                updateCheck: TestServices.updateCheck
                applicationName: "Photobook"
            }
        }

        // As with a large font (a monospace one, 11 pt); width as given
        Component {
            id: largeFontPageComponent

            SettingsPage {
                height: 700
                font.family: "monospace"
                font.pointSize: 11
                connection: TestServices.accountConnection
                hiddenFilterEditor: TestServices.hiddenFilterEditor
                libraryView: TestServices.libraryView
                videoPlayer: TestServices.videoPlayer
                downloader: TestServices.downloader
                updateCheck: TestServices.updateCheck
                applicationName: "Photobook"
            }
        }

        // On a server on this computer
        Component {
            id: localPageComponent

            SettingsPage {
                anchors.fill: parent
                connection: TestServices.localConnection
                hiddenFilterEditor: TestServices.hiddenFilterEditor
                libraryView: TestServices.libraryView
                videoPlayer: TestServices.videoPlayer
                downloader: TestServices.downloader
                updateCheck: TestServices.updateCheck
                applicationName: "Photobook"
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

        function test_startsVideosMutedWhenAsked() {
            const page = shownPage("viewer");
            const startMuted = findChild(page, "startVideosMuted");
            verify(!startMuted.checked);

            mouseClick(startMuted);

            verify(TestServices.videoPlayer.startMuted);
            TestServices.videoPlayer.startMuted = false;
            verify(!startMuted.checked);
        }

        function test_turnsTheUpdateCheckOffAndOn() {
            const page = shownPage("updates");
            const updateCheck = findChild(page, "updateCheck");
            verify(updateCheck.checked);  // on unless turned off

            mouseClick(updateCheck);

            verify(!TestServices.updateCheck.enabled);
            TestServices.updateCheck.enabled = true;
            verify(updateCheck.checked);
        }

        // From the server's info, whatever was dismissed; its button is not clicked: that would open a browser.
        function test_showsTheServersUpdate() {
            const page = createTemporaryObject(localPageComponent, root, {category: "server"});
            const message = findChild(page, "serverUpdate");

            tryVerify(() => message.visible);
            verify(message.text.startsWith("photobook-db 0.4.0 is available for the server. It starts a new line"),
                   message.text);
            compare(message.type, Kirigami.MessageType.Warning);
            compare(message.actions[0].text, "Server Management");
        }

        function test_showsNoUpdateWhenTheServerNamesNone() {
            const page = shownPage("server");

            verify(!findChild(page, "serverUpdate").visible);
        }

        // Not clicked: that would open the test machine's browser.
        function test_offersTheWebAdminToEveryAccount() {
            const page = shownPage("server");
            const button = findChild(page, "openWebAdmin");

            verify(button.visible && button.enabled);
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

            tryCompare(list, "count", 5);
            compare([0, 1, 2, 3, 4].map(index => list.itemAtIndex(index).text),
                    ["Account", "Server", "Library", "Viewer", "Updates"]);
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
                {tag: "update check", setting: "updateCheck", category: "updates"},
            ];
        }

        function test_everySettingIsInItsCategory(data) {
            const page = shownPage("account");

            for (const category of ["account", "server", "library", "viewer", "updates"]) {
                page.category = category;
                compare(findChild(page, data.setting).visible, category === data.category, category);
            }
        }

        // With a large font, at the window's minimum width and at a usual one: no setting reaches past the right edge.
        // Kirigami's FormLayout spilled its fields over it.
        function test_nothingSticksOut_data() {
            return [
                {tag: "minimum width", width: Kirigami.Units.gridUnit * 34},
                {tag: "920 px", width: 920},
            ];
        }

        function test_nothingSticksOut(data) {
            const page = createTemporaryObject(largeFontPageComponent, root, {width: data.width});
            const area = findChild(page, "categoryArea");
            tryCompare(editor, "loading", false);
            tryVerify(() => area.width > 0);
            const outside = [];
            const walk = item => {
                for (const child of item.children) {
                    if (!child.visible || child.width === 0) {
                        continue;
                    }
                    if (child.children.length === 0) {
                        const right = child.mapToItem(area, child.width, 0).x;
                        if (right > area.width + 0.5) {
                            outside.push(child + " ends at " + Math.round(right));
                        }
                    }
                    walk(child);
                }
            };

            for (const category of ["account", "server", "library", "viewer", "updates"]) {
                page.category = category;
                wait(50);  // laid out
                walk(findChild(page, category + "Settings"));
                compare(outside, [], category + " in " + Math.round(area.width));
            }
        }

        // The sidebar's rows as shown: a category's name, or "  " and a setting's
        function sidebarRows(page: SettingsPage): list<string> {
            const list = findChild(page, "settingsCategories");
            const rows = [];
            for (let index = 0; index < list.count; ++index) {
                const row = list.itemAtIndex(index);
                rows.push((row.isSetting ? "  " : "") + row.text);
            }
            return rows;
        }

        function search(page: SettingsPage, text: string) {
            findChild(page, "settingsSearch").text = text;
            const list = findChild(page, "settingsCategories");
            tryVerify(() => list.count === 0 || list.itemAtIndex(list.count - 1) !== null);  // its rows made
        }

        function test_searchListsMatchingSettingsUnderTheirCategory() {
            const page = shownPage("account");

            search(page, "folder");

            compare(sidebarRows(page), ["Library", "  Download folder"]);
        }

        // Every word typed, in a setting's name, its keywords or its category's name
        function test_searchFindsKeywordsAndCategories_data() {
            return [
                {tag: "a keyword", text: "volume", rows: ["Viewer", "  Start videos muted"]},
                {tag: "a category", text: "viewer", rows: ["Viewer", "  Start videos muted", "  Framing"]},
                {tag: "two words", text: "viewer fit", rows: ["Viewer", "  Framing"]},
                {tag: "any case", text: "LOG", rows: ["Account", "  Logged in as", "  Log Out"]},
                {tag: "updates", text: "upgrade", rows: ["Updates", "  Check for new versions"]},
                {tag: "in two categories", text: "tags",
                 rows: ["Server", "  Web admin", "Library", "  Hidden filters"]},
            ];
        }

        function test_searchFindsKeywordsAndCategories(data) {
            const page = shownPage("account");

            search(page, data.text);

            compare(sidebarRows(page), data.rows);
        }

        function test_saysWhenNoSettingMatches() {
            const page = shownPage("account");

            search(page, "wallpaper");

            verify(findChild(page, "noSettingMatches").visible);
            search(page, "");
            verify(!findChild(page, "noSettingMatches").visible);
            compare(sidebarRows(page), ["Account", "Server", "Library", "Viewer", "Updates"]);
        }

        // Scrolled into view in a short window, and marked for a moment
        function test_aClickOpensTheSettingWhereItIs() {
            const page = createTemporaryObject(pageComponent, root, {category: "account", height: 260});
            tryVerify(() => findChild(page, "categoryArea").width > 0);
            search(page, "download");

            mouseClick(findChild(page, "settingsCategories").itemAtIndex(1));

            compare(page.category, "library");
            const area = findChild(page, "categoryArea");
            const section = findChild(page, "downloadSettings");
            tryVerify(() => {
                const top = section.mapToItem(area, 0, 0).y;
                return top >= 0 && top < area.height;
            }, 5000, "the download folder is in view");
            const mark = findChild(page, "settingMark");
            verify(mark.opacity > 0);
            const markTop = mark.mapToItem(area, 0, 0).y;
            fuzzyCompare(markTop, section.mapToItem(area, 0, 0).y - Kirigami.Units.smallSpacing, 1, "around the setting");
        }

        function aboutSpy(page: SettingsPage): SignalSpy {
            return createTemporaryObject(spyComponent, testCase, {target: page, signalName: "aboutRequested"});
        }

        // Below the categories, apart from them; the window opens the page
        function test_aboutOpensFromBelowTheCategories() {
            const page = shownPage("account");
            const about = findChild(page, "page_about");
            const aboutRequested = aboutSpy(page);

            compare(about.text, "About Photobook");
            const lastCategory = findChild(page, "category_updates");
            verify(about.mapToItem(page, 0, 0).y >= lastCategory.mapToItem(page, 0, lastCategory.height).y);
            mouseClick(about);

            compare(aboutRequested.count, 1);
            compare(page.category, "account", "no category of its own");
        }

        function test_searchFindsAbout() {
            const page = shownPage("account");
            const aboutRequested = aboutSpy(page);
            const field = findChild(page, "settingsSearch");
            field.forceActiveFocus();

            search(page, "credits");

            compare(sidebarRows(page), []);
            verify(findChild(page, "page_about").visible);
            verify(!findChild(page, "noSettingMatches").visible);
            keyClick(Qt.Key_Return);
            compare(aboutRequested.count, 1, "Enter opens it, as the only match");

            search(page, "wallpaper");
            verify(findChild(page, "page_about") === null, "not shown when it does not match");
        }

        function test_enterOpensTheFirstMatch() {
            const page = shownPage("account");
            const field = findChild(page, "settingsSearch");
            field.forceActiveFocus();
            search(page, "framing");

            keyClick(Qt.Key_Return);

            compare(page.category, "viewer");
        }

        // Library videos are copied from it, not downloaded.
        function test_hidesDownloadsForAServerOnThisComputer() {
            tryVerify(() => TestServices.localConnection.localLibraryDir.length > 0);
            const local = createTemporaryObject(localPageComponent, root, {category: "library"});

            verify(!findChild(local, "downloadSettings").visible);
            search(local, "download");
            verify(findChild(local, "noSettingMatches").visible, "not found either");
            verify(findChild(local, "showAlbumsTab").visible);
            local.destroy();
            verify(findChild(shownPage(), "downloadSettings").visible);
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
