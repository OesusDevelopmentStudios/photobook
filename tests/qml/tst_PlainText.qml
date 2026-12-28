// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// Names are shown as they are: "<b>Trip</b>" is not a bold "Trip".
Item {
    id: root

    readonly property string markedUpName: "<b>Trip</b>"

    width: 700
    height: 600

    TestCase {
        name: "PlainText"
        when: windowShown

        Component {
            id: libraryTile

            LibraryTile {
                width: 200
                height: 200
                sourceRow: 0
                thumbnailUrl: ""
                largeThumbnailUrl: ""
                fileName: root.markedUpName
                takenAt: new Date(2025, 6, 14)
                mediaWidth: 400
                mediaHeight: 300
                selected: false
                isVideo: false
                durationText: ""
                variantCount: 0
            }
        }

        Component {
            id: albumTile

            AlbumTile {
                width: 200
                height: 200
                sourceRow: 0
                tag: "trip"
                name: root.markedUpName
                coverUrl: ""
                largeCoverUrl: ""
                mediaCount: 3
                selected: false
            }
        }

        Component {
            id: groupHeading

            GroupHeading {
                text: root.markedUpName
            }
        }

        Component {
            id: suggestion

            TagSuggestionContent {
                text: root.markedUpName + "@" + root.markedUpName
                owner: root.markedUpName
                mediaCount: 3
            }
        }

        Component {
            id: iconButton

            IconButton {
                text: root.markedUpName
                Controls.ToolTip.visible: true
            }
        }

        Component {
            id: tagChip

            TagChip {
                editor: FakeTagRowsEditor {}
                modelData: ({tag: "character:trip", name: root.markedUpName, owner: root.markedUpName,
                             change: TagRowsEditor.Change.Kept})
                Controls.ToolTip.visible: true
            }
        }

        Component {
            id: downloadIndicator

            DownloadIndicator {
                action: Kirigami.Action {}
                fileName: root.markedUpName
                filesInRun: 2
            }
        }

        Component {
            id: tabs

            LibraryTabs {
                width: 700
                height: 40
                libraryView: TestServices.libraryView
                centreOf: root
            }
        }

        Component {
            id: tabsSettings

            LibraryTabsSettings {
                width: 600
                tabs: TestServices.libraryView.tabs
                searchSuggestions: TestServices.tabQuerySuggestions
                albumSearchSuggestions: TestServices.albumSearchSuggestions
                queryCheck: TestServices.tabQueryCheck
            }
        }

        Component {
            id: uploadPage

            UploadPage {
                anchors.fill: parent
                uploader: TestServices.uploader
                tagEditor: TestServices.uploadTagEditor
                mediaNameFilters: []
            }
        }

        // The tabs and the files are shared by the tests.
        function cleanup() {
            TestServices.resetLibraryTabs();
            TestServices.uploader.clear();
            TestServices.uploader.dismissOutcome();
        }

        // Every text in the item with the name in it
        function textsWithName(item: var): var {
            if (!item) {
                return [];
            }
            const found = item.textFormat !== undefined && item.text.includes("Trip") ? [item] : [];
            return found.concat(...Array.from(item.children ?? [], child => textsWithName(child)));
        }

        // As the text itself decides it: a rich TextEdit answers with a whole HTML document.
        function verifyShownAsTheyAre(item: var, count: int) {
            tryVerify(() => textsWithName(item).length >= count, 5000, "the name is shown");
            for (const text of textsWithName(item)) {
                verify(text.textFormat === Text.PlainText || !/<[a-z!]/i.test(text.text), text + ": " + text.text);
            }
        }

        function test_namesInLabels_data() {
            return [
                {tag: "album", component: albumTile, count: 1},
                {tag: "group", component: groupHeading, count: 1},
                {tag: "suggestion", component: suggestion, count: 2},
            ];
        }

        function test_namesInLabels(data: var) {
            verifyShownAsTheyAre(createTemporaryObject(data.component, root), data.count);
        }

        function test_aFileNameOverItsThumbnail() {
            const tile = createTemporaryObject(libraryTile, root);

            mouseMove(tile, 100, 100);

            verifyShownAsTheyAre(tile, 1);
        }

        function test_namesInToolTips_data() {
            return [{tag: "button", component: iconButton}, {tag: "chip", component: tagChip}];
        }

        function test_namesInToolTips(data: var) {
            const item = createTemporaryObject(data.component, root);

            verifyShownAsTheyAre(item.Controls.ToolTip.toolTip.contentItem, 1);
        }

        function test_aFileNameInAMenu() {
            const indicator = createTemporaryObject(downloadIndicator, root);
            const menu = findChild(indicator, "downloadMenu");

            menu.open();

            verifyShownAsTheyAre(menu.itemAt(0), 1);
            menu.close();
        }

        function test_tabNames() {
            TestServices.addLibraryTab(root.markedUpName);
            verifyShownAsTheyAre(findChild(createTemporaryObject(tabs, root), "tab_2"), 1);
            const settings = createTemporaryObject(tabsSettings, root);
            verifyShownAsTheyAre(findChild(settings, "tabElement_2"), 1);

            settings.askToRemove(2);

            const dialog = findChild(settings, "removeTabDialog");
            tryCompare(dialog, "opened", true);
            verifyShownAsTheyAre(dialog.contentItem, 1);
            dialog.close();
            tryCompare(dialog, "visible", false);
        }

        function test_aFileToUpload() {
            const page = createTemporaryObject(uploadPage, root);

            TestServices.uploader.addFiles([TestServices.sampleFile("<b>Trip.jpg")]);

            verifyShownAsTheyAre(findChild(page, "fileList"), 1);
        }

        function test_onlyWhatCouldBeATagIsChanged_data() {
            return [
                {tag: "plain", text: "Tom & Ann, 5 > 3", shown: "Tom & Ann, 5 > 3"},
                {tag: "tags", text: "<b>Trip</b>", shown: "<\u2060b>Trip<\u2060/b>"},
                {tag: "empty", text: "", shown: ""},
            ];
        }

        function test_onlyWhatCouldBeATagIsChanged(data: var) {
            compare(PlainText.shown(data.text), data.shown);
        }
    }
}
