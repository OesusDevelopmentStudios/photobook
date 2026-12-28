// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtTest
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The server has two albums: vacation_2015 (84 images, changed last) and garden (3).
Item {
    id: root

    width: 900
    height: 600

    TestCase {
        id: testCase

        name: "AlbumsView"
        when: windowShown

        readonly property Albums albums: TestServices.albums
        property int tileSizeBefore

        Component {
            id: viewComponent

            AlbumsView {
                anchors.fill: parent
                albums: TestServices.albums
                libraryView: TestServices.libraryView
                sidebarWidth: TestServices.librarySidebarWidth
                bulkAlbumEditor: TestServices.bulkAlbumEditor
                searchSuggestions: TestServices.albumSearchSuggestions
            }
        }

        Component {
            id: spyComponent

            SignalSpy {
                signalName: "albumViewerRequested"
            }
        }

        Component {
            id: overviewSpyComponent

            SignalSpy {
                signalName: "albumOverviewRequested"
            }
        }

        function initTestCase() {
            tileSizeBefore = TestServices.libraryView.tileSize;
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
            tryCompare(albums, "count", 2);
        }

        // The choices are remembered in the settings the tests share.
        function cleanup() {
            TestServices.bulkAlbumEditor.clear();
            albums.stopSelecting();
            albums.search("");
            albums.sort = Albums.Sort.RecentlyChanged;
            albums.grouping = Albums.Grouping.None;
            TestServices.libraryView.tileSize = tileSizeBefore;
            TestServices.libraryView.sidebarVisible = true;
            tryCompare(albums, "loading", false);
        }

        // Shown, the tiles up to this one laid out in the grid's columns: at first the grid may still have another width.
        function shownView(lastTile = 1): AlbumsView {
            const view = createTemporaryObject(viewComponent, root);
            const grid = findChild(view, "albumGrid");
            tryVerify(() => {
                const tile = grid.tileAt(lastTile);
                return tile !== null && tile.sourceRow === lastTile
                       && Math.abs(tile.x - (lastTile % grid.tileColumns) * grid.cellWidth) < 1
                       && Math.abs(tile.y - Math.floor(lastTile / grid.tileColumns) * grid.cellHeight) < 1;
            });
            return view;
        }

        function tileAt(view: AlbumsView, index: int): AlbumTile {
            return findChild(view, "albumGrid").tileAt(index);
        }

        function test_aClickOpensTheAlbum() {
            const view = shownView();
            const viewers = createTemporaryObject(spyComponent, root, {target: view});
            const overviews = createTemporaryObject(overviewSpyComponent, root, {target: view});

            mouseClick(tileAt(view, 0), 10, 10, Qt.LeftButton);

            compare(overviews.count, 1);
            compare(overviews.signalArguments[0][0], "vacation_2015");  // its tag, not its name
            compare(viewers.count, 0);
        }

        // Its first photo, as Open in Viewer does
        function test_altClickOpensTheViewer() {
            const view = shownView();
            const viewers = createTemporaryObject(spyComponent, root, {target: view});
            const overviews = createTemporaryObject(overviewSpyComponent, root, {target: view});

            mouseClick(tileAt(view, 1), 10, 10, Qt.LeftButton, Qt.AltModifier);

            compare(viewers.count, 1);
            compare(viewers.signalArguments[0][0], 1);
            compare(overviews.count, 0);
        }

        function test_theAlbumsMenuOffersTheViewer() {
            const view = shownView();
            const viewers = createTemporaryObject(spyComponent, root, {target: view});
            const overviews = createTemporaryObject(overviewSpyComponent, root, {target: view});
            mouseClick(tileAt(view, 1), 10, 10, Qt.RightButton);
            tryVerify(() => findChild(view, "albumMenu")._desktopMenuItem?.opened === true);
            const menu = findChild(view, "albumMenu")._desktopMenuItem;
            compare(menu.itemAt(0).text, "Open");
            compare(menu.itemAt(1).text, "Open in Viewer");

            mouseClick(menu.itemAt(1));

            compare(viewers.count, 1);
            compare(viewers.signalArguments[0][0], 1);  // its row
            compare(overviews.count, 0);
            tryVerify(() => !findChild(view, "albumMenu")._desktopMenuItem?.visible);
        }

        function test_showsTheAlbumsAsTiles() {
            const view = shownView();

            compare(tileAt(view, 0).name, "vacation 2015");
            compare(tileAt(view, 0).mediaCount, 84);
            compare(tileAt(view, 1).name, "garden");
            verify(!findChild(view, "noAlbums").visible);
        }

        // The server sorts.
        function test_sortsByTheChoice() {
            const view = shownView();
            for (const name of ["sortByChange", "sortByNewest", "sortByOldest", "sortByLargest", "sortBySmallest"]) {
                verify(findChild(view, name).visible, name);
            }

            mouseClick(findChild(view, "sortByName"));

            compare(albums.sort, Albums.Sort.Name);
            tryVerify(() => tileAt(view, 0) !== null && tileAt(view, 0).name === "garden");  // laid out anew
        }

        // As the media's: Enter searches; typing alone does not.
        function test_searchesWithEnter() {
            const view = shownView();
            const search = findChild(view, "albumSearch");
            search.forceActiveFocus();

            for (const character of "garden") {
                keyClick(character);
            }
            compare(albums.searchText, "");
            keyClick(Qt.Key_Return);

            compare(albums.searchText, "garden");
            tryCompare(albums, "count", 1);
            tryVerify(() => tileAt(view, 0) !== null && tileAt(view, 0).name === "garden");
        }

        function test_suggestsTheAlbumsOwnTags() {
            const view = shownView();
            const search = findChild(view, "albumSearch");
            search.forceActiveFocus();

            for (const character of "category:co") {
                keyClick(character);
            }

            tryVerify(() => search.suggesting);
            compare(search.suggestions.tagAt(0), "category:comic");
        }

        // Its examples are the media's.
        function test_offersNoSearchHelp() {
            const view = shownView();

            verify(!findChild(findChild(view, "albumSearch"), "searchHelpButton").visible);
        }

        // E.g. emptied when the tests clean up, or kept from before the view was made
        function test_showsASearchStartedElsewhere() {
            albums.search("vac");
            const view = createTemporaryObject(viewComponent, root);  // one album left: not shownView()
            const search = findChild(view, "albumSearch");
            compare(search.text, "vac");

            albums.search("");

            compare(search.text, "");
        }

        function test_saysWhenNoAlbumMatches() {
            const view = shownView();

            albums.search("nothing like it");

            const placeholder = findChild(view, "noAlbums");
            tryCompare(placeholder, "visible", true);
            compare(placeholder.text, "No album matches");
            compare(placeholder.explanation, "nothing like it");
        }

        // Only what is possible: years for a sort by date
        function test_offersYearsOnlyForASortByDate() {
            const view = shownView();
            const year = findChild(view, "groupByYear");
            verify(findChild(view, "groupNone").visible && findChild(view, "groupByCategory").visible);
            verify(!year.visible);

            albums.sort = Albums.Sort.OldestFirst;
            verify(year.visible);
            mouseClick(year);
            compare(albums.grouping, Albums.Grouping.Year);
            albums.sort = Albums.Sort.Name;
            verify(!year.visible);
        }

        // garden is a photo album, vacation_2015 has no category: another order, shown from the top. One album in a row,
        // scrolled to the second, which goes last.
        function test_groupsByCategory() {
            TestServices.libraryView.tileSize = TestServices.libraryView.maximumTileSize;
            albums.sort = Albums.Sort.Name;
            tryCompare(albums, "loading", false);
            const view = shownView(0);
            const grid = findChild(view, "albumGrid");
            compare(grid.tileColumns, 1);
            grid.contentY = grid.contentHeight - grid.height;
            grid.forceLayout();
            compare(grid.topTile(), 1);
            compare(grid.tileAt(1).tag, "vacation_2015");

            mouseClick(findChild(view, "groupByCategory"));

            compare(albums.grouping, Albums.Grouping.Category);
            compare(grid.contentY, grid.originY - grid.topMargin);
            tryVerify(() => grid.itemAtCell(Qt.point(0, 0)) !== null && grid.itemAtCell(Qt.point(0, 0)).heading === "photo");
            tryVerify(() => tileAt(view, 0) !== null && tileAt(view, 0).tag === "garden");
        }

        // Years chosen under a sort by something else: none shown, so None is checked.
        function test_checksTheGroupingShown() {
            const view = shownView();
            albums.grouping = Albums.Grouping.Year;

            verify(findChild(view, "groupNone").checked);
            verify(!findChild(view, "groupByYear").checked);
            albums.sort = Albums.Sort.NewestFirst;
            verify(findChild(view, "groupByYear").checked);
            tryVerify(() => findChild(view, "albumGrid").itemAtCell(Qt.point(0, 0)).heading === "2015");
        }

        // As in the media tab: the button, then a click selects; the panel takes the place of sort and group.
        function test_editTagsStartsSelecting() {
            const view = shownView();
            const overviews = createTemporaryObject(overviewSpyComponent, root, {target: view});
            const viewers = createTemporaryObject(spyComponent, root, {target: view});
            const mark = findChild(tileAt(view, 0), "selectionMark");
            const button = findChild(view, "selectAlbums");
            compare(button.text, "Edit Tags");
            verify(!mark.visible);

            mouseClick(button);

            verify(albums.selecting && mark.visible && !mark.selected);
            compare(button.text, "Done");
            verify(!findChild(view, "sortByName").visible);
            mouseClick(tileAt(view, 0), 10, 10, Qt.LeftButton);
            mouseClick(tileAt(view, 1), 10, 10, Qt.LeftButton, Qt.AltModifier);
            mouseClick(tileAt(view, 1), 10, 10, Qt.RightButton);
            verify(tileAt(view, 0).selected && mark.selected && !tileAt(view, 1).selected);
            compare(overviews.count, 0);
            compare(viewers.count, 0);
            verify(!findChild(view, "albumMenu")._desktopMenuItem?.opened);
            mouseClick(tileAt(view, 0), 10, 10, Qt.LeftButton);
            compare(albums.selectedCount, 0);
        }

        // The window stops it, after asking about unapplied changes.
        function test_doneAsksTheWindow() {
            const view = shownView();
            const stops = createTemporaryObject(spyComponent, root,
                                                {target: view, signalName: "stopSelectingRequested"});
            albums.startSelecting();

            mouseClick(findChild(view, "selectAlbums"));

            compare(stops.count, 1);
            verify(albums.selecting);
        }

        function test_selectsWithCtrlAndShift() {
            const view = shownView();

            mouseClick(tileAt(view, 0), 10, 10, Qt.LeftButton, Qt.ControlModifier);
            verify(albums.selecting);
            compare(albums.selectedCount, 1);
            mouseClick(tileAt(view, 1), 10, 10, Qt.LeftButton, Qt.ShiftModifier);
            compare(albums.selectedCount, 2);
            mouseClick(tileAt(view, 0), 10, 10, Qt.LeftButton, Qt.ControlModifier);
            compare(albums.selectedCount, 1);
            mouseClick(tileAt(view, 0), 10, 10, Qt.LeftButton, Qt.ControlModifier);
            mouseClick(tileAt(view, 0), 10, 10, Qt.LeftButton, Qt.ControlModifier | Qt.ShiftModifier);
            compare(albums.selectedCount, 2);  // added to the other
            mouseClick(tileAt(view, 0), 10, 10, Qt.LeftButton, Qt.ShiftModifier);
            compare(albums.selectedCount, 1);  // in its place
        }

        function test_showsTheSidebarWhileSelecting() {
            TestServices.libraryView.sidebarVisible = false;
            const view = shownView();
            const button = findChild(view, "selectAlbums");
            verify(!button.visible);

            mouseClick(tileAt(view, 0), 10, 10, Qt.LeftButton, Qt.ControlModifier);

            verify(button.visible);
        }

        function test_appliesToTheSelectedAlbums() {
            const editor = TestServices.bulkAlbumEditor;
            const view = shownView();
            const applies = createTemporaryObject(spyComponent, root, {target: editor, signalName: "applied"});
            const apply = findChild(view, "applyToAll");
            albums.toggleSelected(0);
            compare(apply.text, "Apply to 1 Album");
            albums.toggleSelected(1);
            compare(apply.text, "Apply to 2 Albums");
            verify(!apply.enabled);

            tryVerify(() => editor.setSingleValue("rating", "private"));
            tryCompare(apply, "enabled", true);
            mouseClick(apply);

            tryCompare(applies, "count", 1);
            compare(albums.selectedCount, 2);  // for more changes
            verify(!apply.enabled);
        }

        // Kept as is at first; "Automatic", not just "none", for that of each album's strictest photo or video
        function test_offersAnAutomaticRating() {
            const editor = TestServices.bulkAlbumEditor;
            const view = shownView();
            albums.toggleSelected(0);
            tryVerify(() => findChild(view, "valueBox_rating")?.count === 4);
            const box = findChild(view, "valueBox_rating");
            compare(box.currentText, "Keep as is");
            compare(box.textAt(2), "public");

            box.activated(1);

            compare(box.currentText, "Automatic");
            verify(editor.hasChanges);
        }

        function test_hidesTheSidebarWithTheLibrarys() {
            const view = shownView();
            verify(findChild(view, "albumSearch").visible);

            TestServices.libraryView.sidebarVisible = false;

            verify(!findChild(view, "albumSearch").visible);
        }
    }
}
