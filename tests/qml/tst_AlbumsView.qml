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
            albums.filterText = "";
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

        function test_sortsByTheChoice() {
            const view = shownView();

            mouseClick(findChild(view, "sortByName"));

            compare(albums.sort, Albums.Sort.Name);
            tryCompare(tileAt(view, 0), "name", "garden");
        }

        function test_filtersByName() {
            const view = shownView();
            const filter = findChild(view, "albumFilter");
            filter.forceActiveFocus();

            keyClick("g");
            keyClick("a");

            compare(albums.filterText, "ga");
            tryCompare(findChild(view, "albumGrid"), "count", 1);
            compare(tileAt(view, 0).name, "garden");
        }

        // E.g. emptied when the tests clean up, or kept from before the view was made
        function test_showsAFilterSetElsewhere() {
            albums.filterText = "vac";
            const view = createTemporaryObject(viewComponent, root);  // one album left: not shownView()
            const filter = findChild(view, "albumFilter");
            compare(filter.text, "vac");

            albums.filterText = "";

            compare(filter.text, "");
        }

        function test_saysWhenNoAlbumMatches() {
            const view = shownView();

            albums.filterText = "nothing like it";

            const placeholder = findChild(view, "noAlbums");
            tryCompare(placeholder, "visible", true);
            compare(placeholder.text, "No album matches");
        }

        function test_hidesTheSidebarWithTheLibrarys() {
            const view = shownView();
            verify(findChild(view, "albumFilter").visible);

            TestServices.libraryView.sidebarVisible = false;

            verify(!findChild(view, "albumFilter").visible);
        }
    }
}
