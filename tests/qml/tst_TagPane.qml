// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// A library photo with tags in author, category, general and meta; the server lists meta before general, and
// applies the tag changes it is sent.
Item {
    id: root

    width: 400
    height: 600

    TestCase {
        id: testCase

        name: "TagPane"
        when: windowShown

        readonly property TagPaneLayout layout: TestServices.tagPaneLayout
        readonly property TagEditor editor: TestServices.paneTagEditor

        Component {
            id: paneComponent

            TagPane {
                width: 300
                height: 600
                tagEditor: TestServices.paneTagEditor
                layout: TestServices.tagPaneLayout
                offersNewAlbum: true
            }
        }

        // As the window has it
        Component {
            id: newAlbumDialogComponent

            NewAlbumDialog {
                form: TestServices.newAlbumForm
            }
        }

        Component {
            id: newAlbumSpyComponent

            SignalSpy {
                signalName: "newAlbumRequested"
            }
        }

        Component {
            id: overviewSpyComponent

            SignalSpy {
                signalName: "albumOverviewRequested"
            }
        }

        Component {
            id: searchSpyComponent

            SignalSpy {
                signalName: "tagSearchRequested"
            }
        }

        Component {
            id: shortcutComponent

            Shortcut {
                property int count: 0

                sequence: "Escape"
                onActivated: ++count
            }
        }

        function initTestCase() {
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
        }

        // The photo as the server has it at first, not being edited
        function init() {
            TestServices.showSamplePhoto();
        }

        // Folding is remembered in the settings the tests share.
        function cleanup() {
            editor.cancel();
            for (const namespaceName of ["category", "author", "general", "meta"]) {
                layout.setFolded(namespaceName, false);
            }
        }

        // Shown, with every section laid out and the counts in. The list gets its height from the pane's layout a
        // moment after it is made and makes its sections again then; a line places its parts once rendered.
        function shownPane(): TagPane {
            const pane = createTemporaryObject(paneComponent, root);
            const sections = findChild(pane, "tagSections");
            tryCompare(sections, "count", 5);  // album, category, author, general, meta
            tryVerify(() => sections.itemAtIndex(sections.count - 1) !== null);
            tryVerify(() => partOf(pane, "count_category:photo")?.visible ?? false);
            waitForRendering(pane);  // the tags' lines are placed then
            return pane;
        }

        // A part of a section, from the sections shown now: sections made before may linger until deleted.
        function partOf(pane: TagPane, name: string): Item {
            const sections = findChild(pane, "tagSections");
            for (let index = 0; index < sections.count; ++index) {
                const section = sections.itemAtIndex(index);
                const part = section ? findChild(section, name) : null;
                if (part) {
                    return part;
                }
            }
            return null;
        }

        function yOf(pane: TagPane, name: string): real {
            return partOf(pane, name).mapToItem(pane, 0, 0).y;
        }

        // Not a search, as for the other tags
        function test_aClickOnAnAlbumTagLeadsToTheAlbum() {
            const pane = shownPane();
            const overviews = createTemporaryObject(overviewSpyComponent, root, {target: pane});
            const searches = createTemporaryObject(searchSpyComponent, root, {target: pane});

            mouseClick(partOf(pane, "tag_album:vacation_2015"));
            mouseClick(partOf(pane, "tag_general:summer"));

            compare(overviews.count, 1);
            compare(overviews.signalArguments[0][0], "vacation_2015");
            compare(searches.count, 1);
        }

        function test_showsASectionPerNamespaceWithMetaLast() {
            const pane = shownPane();

            compare(partOf(pane, "heading_category").text, "Category");
            compare(partOf(pane, "heading_album").text, "Album");  // a photo's albums; "Album tag" is the overview's
            verify(yOf(pane, "heading_category") < yOf(pane, "heading_author"));
            verify(yOf(pane, "heading_author") < yOf(pane, "heading_general"));
            verify(yOf(pane, "heading_general") < yOf(pane, "heading_meta"));
        }

        function test_writesNamesWithSpacesAndShortCounts() {
            const pane = shownPane();

            compare(partOf(pane, "tag_general:beach_day").text, "beach day");
            compare(partOf(pane, "count_general:beach_day").text, "46k");
        }

        function test_showsTheOwnerDimmedAfterTheName() {
            TestServices.showPhotoWith(["character:hero@sample_studio", "character:villain", "category:photo"]);
            const pane = createTemporaryObject(paneComponent, root);
            tryVerify(() => partOf(pane, "owner_character:hero@sample_studio")?.visible ?? false);
            waitForRendering(pane);

            const name = partOf(pane, "tag_character:hero@sample_studio");
            const owner = partOf(pane, "owner_character:hero@sample_studio");
            compare(name.text, "hero");
            compare(owner.text, "(sample studio)");
            compare(owner.color, partOf(pane, "count_character:hero@sample_studio").color);  // dimmed as the count
            verify(!Qt.colorEqual(owner.color, name.color));
            verify(owner.mapToItem(pane, 0, 0).x > name.mapToItem(pane, name.width, 0).x, "after the name");
            verify(!partOf(pane, "owner_character:villain").visible, "a tag without owner shows none");
        }

        function test_marksTheAutomaticTagsAfterTheOwner() {
            TestServices.showPhotoWithAutomaticTags(
                ["character:hero@sample_studio", "character:villain", "category:photo", "copyright:sample_studio"],
                ["character:hero@sample_studio", "copyright:sample_studio"]);
            const pane = createTemporaryObject(paneComponent, root);
            tryVerify(() => partOf(pane, "automatic_character:hero@sample_studio")?.visible ?? false);
            waitForRendering(pane);

            const mark = partOf(pane, "automatic_character:hero@sample_studio");
            const owner = partOf(pane, "owner_character:hero@sample_studio");
            compare(mark.source, "tools-wizard");
            compare(mark.color, owner.color);  // dimmed as the owner
            verify(mark.mapToItem(pane, 0, 0).x > owner.mapToItem(pane, owner.width, 0).x, "after the owner");
            verify(partOf(pane, "automatic_copyright:sample_studio").visible, "also in the copyright section");
            verify(!partOf(pane, "automatic_character:villain").visible, "a human's tag has none");
            verify(!partOf(pane, "keep_character:hero@sample_studio").visible, "no Keep while not editing");

            mouseMove(mark, mark.width / 2, mark.height / 2);
            tryVerify(() => mark.Controls.ToolTip.toolTip.visible);
            compare(mark.Controls.ToolTip.text, "Automatic");
            compare(mark.Accessible.name, "Automatic");  // not only a shape
        }

        function test_keepsAnAutomaticTagWithItsButtonUntilPressedAgain() {
            TestServices.showPhotoWithAutomaticTags(["general:summer", "general:beach_day", "category:photo"],
                                                    ["general:summer"]);
            editor.startEditing();
            const pane = createTemporaryObject(paneComponent, root);
            tryVerify(() => partOf(pane, "keep_general:summer")?.visible ?? false);
            waitForRendering(pane);
            const keep = partOf(pane, "keep_general:summer");
            verify(partOf(pane, "automatic_general:summer").visible, "marked while editing");
            verify(!partOf(pane, "automatic_general:beach_day").visible);
            verify(!partOf(pane, "keep_general:beach_day").visible, "a human's tag has none");
            verify(keep.mapToItem(pane, 0, 0).x < partOf(pane, "remove_general:summer").mapToItem(pane, 0, 0).x,
                   "beside Remove");
            compare(keep.text, "Keep This Automatic Tag");

            mouseClick(keep);
            tryVerify(() => !partOf(pane, "automatic_general:summer").visible);
            verify(editor.hasChanges);
            const undo = partOf(pane, "keep_general:summer");
            compare(undo.icon.name, "edit-undo");
            compare(undo.text, "Leave This Tag Automatic");

            mouseClick(undo);
            tryVerify(() => partOf(pane, "automatic_general:summer").visible);
            verify(!editor.hasChanges);
        }

        function test_keepsTheAutomaticValueOfADropdownAsATag() {
            TestServices.showPhotoWithAutomaticTags(["general:summer", "category:photo", "rating:public"],
                                                    ["rating:public"]);
            editor.startEditing();
            const pane = createTemporaryObject(paneComponent, root);
            tryVerify(() => partOf(pane, "keep_rating:public")?.visible ?? false);
            waitForRendering(pane);
            verify(partOf(pane, "automatic_rating:public").visible);
            const box = partOf(pane, "valueBox_rating");
            verify(partOf(pane, "keep_rating:public").mapToItem(pane, 0, 0).x > box.mapToItem(pane, 0, 0).x,
                   "beside the box");

            mouseClick(partOf(pane, "keep_rating:public"));
            tryVerify(() => !partOf(pane, "automatic_rating:public").visible);
            verify(editor.hasChanges);
            compare(partOf(pane, "keep_rating:public").text, "Leave This Tag Automatic");

            mouseClick(partOf(pane, "keep_rating:public"));
            tryVerify(() => partOf(pane, "automatic_rating:public").visible);
            verify(!editor.hasChanges);
        }

        function test_anotherValueOfADropdownHasNoMarkOrKeep() {
            TestServices.showPhotoWithAutomaticTags(["general:summer", "category:photo", "rating:public"],
                                                    ["rating:public"]);
            editor.startEditing();
            const pane = createTemporaryObject(paneComponent, root);
            tryVerify(() => partOf(pane, "keep_rating:public")?.visible ?? false);

            verify(editor.setSingleValue("rating", "private"));

            tryVerify(() => partOf(pane, "keep_rating:private") !== null);
            verify(!partOf(pane, "keep_rating:private").visible);
            verify(!partOf(pane, "automatic_rating:private").visible);
            verify(!partOf(pane, "keep_category:photo").visible, "a human's value has none");
        }

        function test_aRemovedTagCannotBeKept() {
            TestServices.showPhotoWithAutomaticTags(["general:summer", "category:photo"], ["general:summer"]);
            editor.startEditing();
            const pane = createTemporaryObject(paneComponent, root);
            tryVerify(() => partOf(pane, "keep_general:summer")?.visible ?? false);

            mouseClick(partOf(pane, "remove_general:summer"));

            tryVerify(() => !partOf(pane, "keep_general:summer").visible);
        }

        function test_shortCount_data() {
            return [
                {tag: "two digits", count: 40, shown: "40"},
                {tag: "below a thousand", count: 999, shown: "999"},
                {tag: "a thousand", count: 1000, shown: "1.0k"},
                {tag: "above a thousand", count: 1234, shown: "1.2k"},
                {tag: "rounds up to ten thousand", count: 9999, shown: "10k"},
                {tag: "just below", count: 9949, shown: "9.9k"},
                {tag: "below a million", count: 999499, shown: "999k"},
                {tag: "rounds up to a million", count: 999500, shown: "1.0m"},
                {tag: "above a million", count: 3100000, shown: "3.1m"},
                {tag: "millions", count: 12300000, shown: "12m"},
            ];
        }

        function test_shortCount(data) {
            const pane = createTemporaryObject(paneComponent, root);

            compare(pane.shortCount(data.count), data.shown);
        }

        function test_coloursTheBuiltInNamespaces() {
            const pane = shownPane();
            const theme = pane.Kirigami.Theme;

            compare(partOf(pane, "tag_author:sample_artist").color, theme.neutralTextColor);
            compare(partOf(pane, "tag_category:photo").color, theme.visitedLinkColor);
            compare(partOf(pane, "tag_meta:jpeg").color, theme.activeTextColor);
            compare(partOf(pane, "tag_general:summer").color, theme.textColor);
        }

        function test_foldsAndUnfoldsASection() {
            const pane = shownPane();

            mouseClick(partOf(pane, "heading_general"));

            verify(layout.foldedNamespaces.includes("general"));
            compare(partOf(pane, "heading_general").text, "General (2)");
            tryVerify(() => partOf(pane, "tag_general:summer") === null);
            verify(partOf(pane, "tag_meta:jpeg") !== null, "the other sections stay open");

            mouseClick(partOf(pane, "heading_general"));

            verify(!layout.foldedNamespaces.includes("general"));
            tryVerify(() => partOf(pane, "tag_general:summer") !== null);
        }

        function editingPane(): TagPane {
            const pane = shownPane();
            mouseClick(findChild(pane, "editTags"));
            verify(editor.editing);
            const sections = findChild(pane, "tagSections");
            tryVerify(() => sections.count > 4 && sections.itemAtIndex(sections.count - 1) !== null);
            waitForRendering(pane);
            return pane;
        }

        function type(text: string) {
            for (const character of text) {
                keyClick(character);
            }
        }

        // Every namespace users tag with, also empty ones; meta without controls
        function test_showsEveryNamespaceWhileEditing() {
            const pane = editingPane();

            verify(partOf(pane, "heading_character") !== null, "no tags in it, still a section");
            verify(partOf(pane, "remove_general:summer").visible);
            verify(partOf(pane, "addField_general").visible, "the field is there, as in bulk editing");
            verify(partOf(pane, "addField_character").visible);
            verify(partOf(pane, "tag_meta:jpeg") !== null);
            verify(partOf(pane, "remove_meta:jpeg") === null || !partOf(pane, "remove_meta:jpeg").visible);
            verify(partOf(pane, "addField_meta") === null || !partOf(pane, "addField_meta").visible);
            verify(!findChild(pane, "editTags").visible);
        }

        function test_hasDropdownsForCategoryAndRating() {
            const pane = editingPane();

            verify(partOf(pane, "valueBox_category").visible);
            verify(partOf(pane, "valueBox_rating").visible);
            verify(partOf(pane, "tag_category:photo") === null, "the dropdown shows the value");
            verify(!partOf(pane, "valueBox_general").visible);
        }

        function test_strikesOutARemovedTagUntilRestored() {
            const pane = editingPane();

            mouseClick(partOf(pane, "remove_general:summer"));

            verify(partOf(pane, "tag_general:summer").font.strikeout);
            verify(editor.hasChanges);

            compare(partOf(pane, "remove_general:summer").text, "Restore This Tag");
            mouseClick(partOf(pane, "remove_general:summer"));

            verify(!partOf(pane, "tag_general:summer").font.strikeout);
            verify(!editor.hasChanges);
        }

        // Enter adds and keeps the focus for the next one.
        function test_addsTagsOneAfterAnother() {
            const pane = editingPane();
            const field = partOf(pane, "addField_general");
            mouseClick(field);
            verify(field.activeFocus);

            type("sand");
            keyClick(Qt.Key_Return);
            type("sea");
            keyClick(Qt.Key_Return);

            verify(partOf(pane, "tag_general:sand") !== null);
            verify(partOf(pane, "tag_general:sea") !== null);
            verify(field.activeFocus && field.text === "");

            keyClick(Qt.Key_Escape);

            verify(field.visible && !field.activeFocus, "Escape leaves the field, which stays");
            verify(editor.editing, "Escape ends nothing");
        }

        // Only in the album field, with what is typed there
        function test_offersANewAlbumBesideTheAlbumField() {
            const pane = editingPane();
            const requests = createTemporaryObject(newAlbumSpyComponent, root, {target: pane});
            verify(partOf(pane, "newAlbum_album").visible);
            verify(!partOf(pane, "newAlbum_general").visible);
            const field = partOf(pane, "addField_album");
            verify(partOf(pane, "newAlbum_album").mapToItem(pane, 0, 0).x >= field.mapToItem(pane, 0, 0).x + field.width,
                   "at the field's end");
            mouseClick(field);
            type("Garden Party");

            mouseClick(partOf(pane, "newAlbum_album"));

            compare(requests.count, 1);
            compare(requests.signalArguments[0][0], "Garden Party");
        }

        function test_addsOnlyAnAlbumThatExists() {
            const pane = editingPane();
            mouseClick(partOf(pane, "addField_album"));

            type("nowhere");
            keyClick(Qt.Key_Return);
            tryCompare(editor, "errorMessage", "There is no such album.");
            verify(partOf(pane, "tag_album:nowhere") === null);
            compare(partOf(pane, "addField_album").text, "nowhere");

            partOf(pane, "addField_album").clear();
            type("Garden");
            keyClick(Qt.Key_Return);
            tryVerify(() => partOf(pane, "tag_album:garden") !== null);
            compare(editor.errorMessage, "");
        }

        // From what was typed, with a category; made on the server when saved, before the photo's changes
        function test_makesANewAlbumWhenSaved() {
            const pane = editingPane();
            const dialog = createTemporaryObject(newAlbumDialogComponent, root);
            pane.newAlbumRequested.connect(typedName => dialog.openFor(editor, typedName));
            const createdBefore = TestServices.createdAlbums().length;
            mouseClick(partOf(pane, "addField_album"));
            type("Garden Party");

            mouseClick(partOf(pane, "newAlbum_album"));

            tryCompare(dialog, "opened", true);
            compare(findChild(dialog, "newAlbumTag").text, "garden_party");
            const category = findChild(dialog, "newAlbumCategory");
            tryCompare(category, "count", 3);
            category.currentIndex = 1;
            category.activated(1);
            dialog.customFooterActions[0].trigger();
            tryCompare(dialog, "visible", false);  // while it closes, its overlay takes the clicks
            tryVerify(() => partOf(pane, "tag_album:garden_party") !== null);
            compare(TestServices.createdAlbums().length, createdBefore);

            mouseClick(findChild(pane, "saveTags"));

            tryCompare(editor, "editing", false);
            const created = TestServices.createdAlbums();
            compare(created.length, createdBefore + 1);
            compare(created[created.length - 1], {tag: "garden_party", name: "Garden Party", tags: ["category:comic"]});
            tryVerify(() => partOf(pane, "tag_album:garden_party") !== null);
        }

        // Left, what is typed is still a change, and saved with the rest.
        function test_keepsTypedTextWhenTheFocusMoves() {
            const pane = editingPane();
            mouseClick(partOf(pane, "addField_general"));
            type("dune");

            mouseClick(partOf(pane, "addField_author"));  // the focus moves to another section's field

            verify(partOf(pane, "addField_author").activeFocus);
            compare(partOf(pane, "addField_general").text, "dune");
            verify(editor.hasChanges);

            mouseClick(findChild(pane, "saveTags"));

            tryCompare(editor, "editing", false);
            tryVerify(() => partOf(pane, "tag_general:dune") !== null);
        }

        function test_addsAClickedSuggestion() {
            const pane = editingPane();
            mouseClick(partOf(pane, "addField_general"));
            type("s");
            const suggestions = findChild(partOf(pane, "addField_general"), "tagSuggestionList");
            tryVerify(() => suggestions.itemAtIndex(0) !== null);

            mouseClick(suggestions.itemAtIndex(0));

            tryVerify(() => partOf(pane, "tag_general:sample_hero") !== null);
        }

        function test_escapeClosesTheSuggestionsThenLeavesTheField() {
            const pane = editingPane();
            const pageEscape = createTemporaryObject(shortcutComponent, root);
            const field = partOf(pane, "addField_general");
            mouseClick(field);
            type("s");
            tryVerify(() => field.offersSuggestions);

            keyClick(Qt.Key_Escape);

            verify(!field.offersSuggestions);
            verify(field.visible && field.activeFocus);
            compare(field.text, "s");
            compare(pageEscape.count, 0);
            pageEscape.enabled = false;  // as the viewer's outside full screen

            type("a");
            tryVerify(() => field.offersSuggestions, 5000, "typing on brings them back");
            keyClick(Qt.Key_Escape);
            keyClick(Qt.Key_Escape);

            verify(field.visible && !field.activeFocus);
            compare(field.text, "sa");
        }

        // After '@' the owners, completing the name: shown "hero (sample_studio)", added as hero@sample_studio
        function test_suggestsOwnersAfterTheName() {
            const pane = editingPane();
            mouseClick(partOf(pane, "addField_general"));
            type("hero@");
            const suggestions = findChild(partOf(pane, "addField_general"), "tagSuggestionList");
            tryVerify(() => suggestions.itemAtIndex(0) !== null);

            const row = suggestions.itemAtIndex(0);
            compare(findChild(row, "suggestionName").text, "hero");
            compare(findChild(row, "suggestionOwner").text, "(sample_studio)");
            verify(!findChild(row, "suggestionCount").visible, "no count: the tag may be new");
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Return);

            tryVerify(() => partOf(pane, "tag_general:hero@sample_studio") !== null);
        }

        // The suggestions are one list per editor, for the field typed in last: another field's keys leave it alone.
        function test_keysChooseOnlyTheSuggestionsShown() {
            const pane = editingPane();
            mouseClick(partOf(pane, "addField_general"));
            type("s");
            tryVerify(() => findChild(partOf(pane, "addField_general"), "tagSuggestionList").count > 0);
            mouseClick(partOf(pane, "addField_author"));
            verify(partOf(pane, "addField_author").activeFocus);

            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Return);

            verify(partOf(pane, "tag_author:sample_hero") === null);
        }

        function test_savesTheChanges() {
            const pane = editingPane();
            mouseClick(partOf(pane, "remove_general:summer"));

            mouseClick(findChild(pane, "saveTags"));

            tryCompare(editor, "editing", false);
            tryVerify(() => partOf(pane, "tag_general:summer") === null);
            verify(findChild(pane, "editTags").visible);
        }

        function test_cancelDropsTheChanges() {
            const pane = editingPane();
            mouseClick(partOf(pane, "remove_general:summer"));

            mouseClick(findChild(pane, "cancelTags"));

            verify(!editor.editing);
            verify(!partOf(pane, "tag_general:summer").font.strikeout);
        }

        // A folded section has no controls showing.
        function test_foldsWhileEditing() {
            const pane = editingPane();

            mouseClick(partOf(pane, "heading_general"));

            verify(!partOf(pane, "addField_general").visible);
            tryVerify(() => partOf(pane, "remove_general:summer") === null);
        }

        // As the user would type it in the search: general tags without their namespace
        function test_searchesTheLibraryForAClickedTag() {
            const pane = shownPane();
            const searches = createTemporaryObject(searchSpyComponent, root, {target: pane});

            mouseClick(partOf(pane, "tag_general:summer"));
            mouseClick(partOf(pane, "tag_author:sample_artist"));

            compare(searches.count, 2);
            compare(searches.signalArguments[0][0], "summer");
            compare(searches.signalArguments[1][0], "author:sample_artist");
        }

        // The server would put it back while a tag of its owner is there.
        function test_offersToRemoveACopyrightTagOnlyWithoutItsOwnersTags() {
            TestServices.showPhotoWith(["general:hero@sample_studio", "copyright:sample_studio",
                                        "copyright:another_studio"]);
            const pane = createTemporaryObject(paneComponent, root);
            editor.startEditing();
            tryVerify(() => partOf(pane, "remove_copyright:another_studio")?.visible ?? false);
            verify(!partOf(pane, "remove_copyright:sample_studio").visible);

            editor.removeTag("general:hero@sample_studio");

            tryVerify(() => partOf(pane, "remove_copyright:sample_studio")?.visible ?? false);
        }

        // The owners after the users' namespaces, before the file's own data
        function test_showsTheCopyrightSectionBeforeMeta() {
            TestServices.showPhotoWith(["general:hero@sample_studio", "copyright:sample_studio", "meta:jpeg"]);
            const pane = createTemporaryObject(paneComponent, root);
            tryVerify(() => partOf(pane, "tag_copyright:sample_studio")?.visible ?? false);
            waitForRendering(pane);

            compare(partOf(pane, "heading_copyright").text, "Copyright");
            verify(yOf(pane, "heading_general") < yOf(pane, "heading_copyright"));
            verify(yOf(pane, "heading_copyright") < yOf(pane, "heading_meta"));
        }

        function test_searchTextFor_data() {
            return [
                {tag: "a general tag", text: "general:summer", search: "summer"},
                {tag: "another namespace", text: "rating:public", search: "rating:public"},
                {tag: "a general name with a colon", text: "general:re:zero", search: "general:re:zero"},
                {tag: "an owned general tag", text: "general:hero@sample_studio", search: "hero@sample_studio"},
                {tag: "an owned tag", text: "character:hero@sample_studio", search: "character:hero@sample_studio"},
                {tag: "an owner", text: "copyright:sample_studio", search: "copyright:sample_studio"},
            ];
        }

        function test_searchTextFor(data) {
            const pane = createTemporaryObject(paneComponent, root);

            compare(pane.searchTextFor(data.text), data.search);
        }

        // A click while editing is for the controls, not for a search.
        function test_searchesNothingWhileEditing() {
            const pane = editingPane();
            const searches = createTemporaryObject(searchSpyComponent, root, {target: pane});

            mouseClick(partOf(pane, "tag_general:summer"));

            compare(searches.count, 0);
        }


        // As for the next image, or after a restart
        function test_keepsASectionFolded() {
            layout.setFolded("meta", true);

            const pane = shownPane();

            compare(partOf(pane, "heading_meta").text, "Meta (1)");
            verify(partOf(pane, "tag_meta:jpeg") === null);
        }
    }
}
