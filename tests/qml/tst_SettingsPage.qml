// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

Item {
    id: root

    width: 800
    height: 700

    TestCase {
        id: testCase

        name: "SettingsPage"
        when: windowShown

        Component {
            id: pageComponent

            SettingsPage {
                anchors.fill: parent
                connection: TestServices.accountConnection
                libraryView: TestServices.libraryView
                sidebarWidth: TestServices.settingsSidebarWidth
                tabQuerySuggestions: TestServices.tabQuerySuggestions
                albumSearchSuggestions: TestServices.albumSearchSuggestions
                tabQueryCheck: TestServices.tabQueryCheck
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
                libraryView: TestServices.libraryView
                sidebarWidth: TestServices.settingsSidebarWidth
                tabQuerySuggestions: TestServices.tabQuerySuggestions
                albumSearchSuggestions: TestServices.albumSearchSuggestions
                tabQueryCheck: TestServices.tabQueryCheck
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
                libraryView: TestServices.libraryView
                sidebarWidth: TestServices.settingsSidebarWidth
                tabQuerySuggestions: TestServices.tabQuerySuggestions
                albumSearchSuggestions: TestServices.albumSearchSuggestions
                tabQueryCheck: TestServices.tabQueryCheck
                videoPlayer: TestServices.videoPlayer
                downloader: TestServices.downloader
                updateCheck: TestServices.updateCheck
                applicationName: "Photobook"
            }
        }

        function initTestCase() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
        }

        // Opened at a category, laid out: the sidebar has its rows, the settings their width, the tabs their places.
        function shownPage(category = "library", component = pageComponent): SettingsPage {
            const page = createTemporaryObject(component, root, {category: category});
            tryVerify(() => findChild(page, "categoryArea").width > 0
                            && findChild(page, "settingsCategories").itemAtIndex(3) !== null);
            if (category === "library") {
                tryVerify(() => findChild(page, "tabElement_1")?.x > findChild(page, "tabElement_0").x);
            }
            return page;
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
            const page = shownPage("server", localPageComponent);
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
            const page = shownPage("server");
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

        // The framing is remembered in the settings the tests share.
        function cleanup() {
            TestServices.videoPlayer.fit = VideoPlayer.VideoFit.Fit;
        }

        // Each setting shows in its category only.
        function test_everySettingIsInItsCategory_data() {
            return [
                {tag: "log out", setting: "logOut", category: "account"},
                {tag: "server address", setting: "serverAddress", category: "server"},
                {tag: "web admin", setting: "openWebAdmin", category: "server"},
                {tag: "library tabs", setting: "libraryTabsSettings", category: "library"},
                {tag: "start muted", setting: "startVideosMuted", category: "viewer"},
                {tag: "download folder", setting: "chooseDownloadFolder", category: "server"},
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
            tryVerify(() => area.width > 0);
            tryVerify(() => findChild(page, "tabElement_1")?.x > findChild(page, "tabElement_0").x);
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

            compare(sidebarRows(page), ["Server", "  Download folder"]);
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
                 rows: ["Server", "  Web admin", "Library", "  Library tabs"]},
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

            compare(page.category, "server");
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
            const local = shownPage("server", localPageComponent);

            verify(!findChild(local, "downloadSettings").visible);
            search(local, "download");
            verify(findChild(local, "noSettingMatches").visible, "not found either");
            verify(findChild(local, "serverSettings").visible, "the category is shown, without the downloads");
            local.destroy();
            verify(findChild(shownPage("server"), "downloadSettings").visible);
        }

    }
}
