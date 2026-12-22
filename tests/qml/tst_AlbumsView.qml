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

        Component {
            id: viewComponent

            AlbumsView {
                anchors.fill: parent
                albums: TestServices.albums
                libraryView: TestServices.libraryView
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
            tryCompare(TestServices.accountConnection, "state", Connection.State.LoggedIn);
            tryCompare(albums, "count", 2);
        }

        // The choices are remembered in the settings the tests share.
        function cleanup() {
            albums.search("");
            albums.sort = Albums.Sort.RecentlyChanged;
            TestServices.libraryView.sidebarVisible = true;
            tryCompare(albums, "loading", false);
        }

        // Shown, with its tiles laid out
        function shownView(): AlbumsView {
            const view = createTemporaryObject(viewComponent, root);
            const grid = findChild(view, "albumGrid");
            tryVerify(() => grid.itemAtIndex(1) !== null);
            return view;
        }

        function tileAt(view: AlbumsView, index: int): AlbumTile {
            return findChild(view, "albumGrid").itemAtIndex(index);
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
            tryCompare(tileAt(view, 0), "name", "garden");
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
            tryCompare(findChild(view, "albumGrid"), "count", 1);
            compare(tileAt(view, 0).name, "garden");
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

        function test_hidesTheSidebarWithTheLibrarys() {
            const view = shownView();
            verify(findChild(view, "albumSearch").visible);

            TestServices.libraryView.sidebarVisible = false;

            verify(!findChild(view, "albumSearch").visible);
        }
    }
}
