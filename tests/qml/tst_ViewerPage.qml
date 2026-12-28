// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

import QtQuick
import QtQuick.Controls as Controls
import QtTest
import org.kde.kirigami as Kirigami
import io.github.oesusdevelopmentstudios.photobook
import photobook.tests

// The whole viewer page in a window, one window per test case: a window destroyed while its toolbar still builds its
// buttons fills the log.
Item {
    id: root

    Component {
        id: windowComponent

        Kirigami.ApplicationWindow {
            id: testWindow

            required property Connection connection
            // Opened from another page, as from the library, rather than at the start: Back leads there.
            property bool behindAnotherPage: false
            readonly property Component viewer: viewerPage

            visible: true
            width: 900
            height: 600
            pageStack.columnView.columnResizeMode: Kirigami.ColumnView.SingleColumn  // as the app's window
            pageStack.initialPage: behindAnotherPage ? [firstPage, viewerPage] : viewerPage

            Component {
                id: firstPage

                Kirigami.Page {}
            }

            Component {
                id: viewerPage

                ViewerPage {
                    viewer: TestServices.viewer
                    viewTransform: TestServices.viewTransform
                    navigator: TestServices.navigator
                    variants: TestServices.variants
                    slideshow: TestServices.slideshow
                    connection: testWindow.connection
                    tagEditor: TestServices.tagEditor
                    tagPaneLayout: TestServices.tagPaneLayout
                    tagPaneWidth: TestServices.tagPaneWidth
                    uploader: TestServices.uploader
                    mediaActions: TestServices.mediaActions
                    videoPlayer: TestServices.videoPlayer
                }
            }
        }
    }

    // Pushed over the viewer, as the Album Overview, Settings or Upload page is
    Component {
        id: coveringPage

        Kirigami.Page {
            title: "Album"
        }
    }

    // The texts of the right-click menu's entries that show, in their order
    function rightClickMenu(testCase: TestCase, window: Kirigami.ApplicationWindow): list<string> {
        const mediaArea = testCase.findChild(window, "mediaArea");
        testCase.tryVerify(() => mediaArea.width > 0);
        testCase.mouseClick(mediaArea, mediaArea.width / 2, mediaArea.height / 2, Qt.RightButton);
        const menu = openedMenu(testCase, window);
        const texts = [];
        for (let index = 0; index < menu.count; ++index) {
            const item = menu.itemAt(index);
            if (item.visible && item.text) {
                texts.push(item.text);
            }
        }

        return texts;
    }

    // ConvergentContextMenu makes a new menu on each popup(); on a desktop it is this Menu.
    function openedMenu(testCase: TestCase, window: Kirigami.ApplicationWindow): Controls.Menu {
        testCase.tryVerify(() => testCase.findChild(window, "mediaMenu")._desktopMenuItem?.opened === true);
        return testCase.findChild(window, "mediaMenu")._desktopMenuItem;
    }

    // Gone, not only closed: a click while it fades out would only dismiss it.
    function closeMenu(testCase: TestCase, window: Kirigami.ApplicationWindow) {
        testCase.findChild(window, "mediaMenu")._desktopMenuItem?.close();
        testCase.tryVerify(() => !testCase.findChild(window, "mediaMenu")._desktopMenuItem?.visible);
    }

    // A local photo, not logged in
    TestCase {
        name: "ViewerPage"
        when: windowShown

        SignalSpy {
            id: shareRequests

            signalName: "shareRequested"
        }

        property Kirigami.ApplicationWindow window: null

        function initTestCase() {
            window = windowComponent.createObject(root, {connection: TestServices.connection});
        }

        function cleanupTestCase() {
            window.destroy();
        }

        function cleanup() {
            root.closeMenu(this, window);
            while (TestServices.viewTransform.rotationAngle !== 0) {
                TestServices.viewTransform.rotateClockwise();
            }
        }

        function test_noHomeWithoutAServer() {
            verify(!findChild(window, "homeButton").visible);
            const title = findChild(window, "pageTitle");
            window.pageStack.currentItem.title = "2 of 5";  // the position, as a folder gives it

            // As far from the edge as Kirigami's own title
            tryVerify(() => title.mapToItem(window.contentItem, 0, 0).x === Kirigami.Units.gridUnit);
            compare(title.text, "2 of 5");
        }

        function test_noTitleWhileImmersive() {
            const page = window.pageStack.currentItem;
            const title = () => findChild(page.globalToolBarItem, "pageTitle");
            tryVerify(() => title()?.visible && page.globalToolBarItem.height > 0);

            page.videoFullScreen = true;
            window.pageStack.globalToolBar.style = Kirigami.ApplicationHeaderStyle.None;
            tryVerify(() => title() !== null && !title().visible);
            tryVerify(() => page.globalToolBarItem.height === 0);

            page.videoFullScreen = false;
            window.pageStack.globalToolBar.style = Kirigami.ApplicationHeaderStyle.Auto;
            tryVerify(() => title()?.visible && page.globalToolBarItem.height > 0);
        }

        function test_rightClickShowsTheItemsActions() {
            compare(root.rightClickMenu(this, window),
                    ["Copy Image", "Open Containing Folder", "Rotate Left", "Rotate Right", "Move to Trash"]);
        }

        // The texts of the page's actions that show, but for the overflow menu's own
        function shownActions(): list<string> {
            const inToolbar = action => action.visible && action.displayHint !== Kirigami.DisplayHint.AlwaysHide;
            return window.pageStack.currentItem.actions.filter(inToolbar).map(action => action.text);
        }

        function action(text: string): Kirigami.Action {
            return window.pageStack.currentItem.actions.find(action => action.text === text);
        }

        // Nothing to step to: no steps and no slideshow. At the last of several, Next only waits, where it is.
        function test_stepsOnlyWhereThereIsMore() {
            window.width = 1600;  // room for every button
            const previous = findChild(window, "previousButton");
            const next = findChild(window, "nextButton");
            tryVerify(() => shownActions().includes("Zoom In"));
            verify(!previous.visible);
            verify(!next.visible);
            verify(!shownActions().includes("Slideshow"));

            TestServices.browsePhotos(2);

            tryVerify(() => next.visible && next.enabled);
            verify(previous.visible);
            verify(!previous.enabled);
            compare(shownActions().filter(text => text === "Slideshow").length, 1);
            tryVerify(() => next.width > 0 && next.x > 0);  // laid out
            mouseClick(next);
            compare(TestServices.navigator.currentIndex, 1);
            verify(previous.enabled);
            verify(next.visible);
            verify(!next.enabled);
            mouseClick(previous);
            compare(TestServices.navigator.currentIndex, 0);
            TestServices.stopBrowsing();
            window.width = 900;
        }

        function test_theArrowKeysStep() {
            TestServices.browsePhotos(2);
            tryVerify(() => TestServices.navigator.canGoToNext);
            window.requestActivate();
            tryVerify(() => window.active);

            keyClick(Qt.Key_Right);
            compare(TestServices.navigator.currentIndex, 1);
            keyClick(Qt.Key_Left);
            compare(TestServices.navigator.currentIndex, 0);
            // Also without the header, as in a slideshow
            window.pageStack.currentItem.videoFullScreen = true;
            verify(!findChild(window, "nextButton").visible);
            keyClick(Qt.Key_Right);
            compare(TestServices.navigator.currentIndex, 1);
            window.pageStack.currentItem.videoFullScreen = false;
            TestServices.stopBrowsing();
        }

        // Clicked through a folder of photos and videos, whose toolbars differ
        function test_theStepsStayInPlace() {
            const next = findChild(window, "nextButton");
            const previous = findChild(window, "previousButton");
            const title = findChild(window, "pageTitle");
            const place = item => item.mapToItem(window.contentItem, 0, 0).x;
            TestServices.showSize(4000, 3000);
            TestServices.browsePhotos(2);
            tryVerify(() => next.visible);
            wait(200);  // laid out
            const previousBefore = place(previous);
            const nextBefore = place(next);
            // The position between them; nothing is before them to be kept apart from
            verify(place(title) >= previousBefore + previous.width);
            verify(nextBefore >= place(title) + title.width);
            verify(!findChild(window, "stepsSeparator").visible);

            TestServices.navigator.goToNext();
            TestServices.showLibraryVideo();
            tryVerify(() => !action("Rotate Left").visible);
            wait(200);

            compare(place(previous), previousBefore);
            compare(place(next), nextBefore);
            window.width = 100;  // far too narrow: the position gives way, not the steps
            wait(200);
            verify(place(next) < nextBefore);
            const titleRow = title.parent;
            verify(titleRow.width >= next.mapToItem(titleRow, next.width, 0).x);
            window.width = 900;
            TestServices.showLocalPhoto();
            TestServices.stopBrowsing();
        }

        // One button, named after what it does next
        function test_actualSizeTurnsIntoFit() {
            window.width = 1600;
            TestServices.showSize(4000, 3000);
            tryVerify(() => shownActions().includes("Actual Size"));
            verify(!shownActions().includes("Fit"));

            action("Actual Size").trigger();

            compare(TestServices.viewTransform.scale, 1);
            tryVerify(() => shownActions().includes("Fit"));
            verify(!shownActions().includes("Actual Size"));
            action("Fit").trigger();
            verify(TestServices.viewTransform.fitToWindow);
            tryVerify(() => shownActions().includes("Actual Size"));
            window.width = 900;
        }

        // Zoomed in by hand the button is Fit; the key still leads to the actual size.
        function test_actualSizeByItsKeyFromAnyZoom() {
            TestServices.showSize(4000, 3000);
            TestServices.viewTransform.zoomIn();
            verify(action("Fit").visible);
            verify(!action("Actual Size").visible);
            window.requestActivate();
            tryVerify(() => window.active);

            keyClick(Qt.Key_0, Qt.ControlModifier);

            compare(TestServices.viewTransform.scale, 1);
            TestServices.showSize(4000, 3000);
        }

        // It fits at its actual size already.
        function test_neitherForASmallPhoto() {
            TestServices.showSize(40, 30);

            verify(!action("Fit").visible);
            verify(!action("Actual Size").visible);
            TestServices.showSize(4000, 3000);
        }

        function test_offersToShare() {
            const page = window.pageStack.currentItem;
            const share = () => page.actions.find(action => action.text === "Share");
            tryVerify(() => share()?.visible && share().enabled);
            shareRequests.target = page;
            tryVerify(() => share().children.length > 2);
            verify(!page.actions.some(action => action.text === "Copy Image"));  // in the menu instead

            share().children.find(target => target.text === "Send via Email").trigger();

            compare(shareRequests.count, 1);
            compare(shareRequests.signalArguments[0][0], "emailplugin");
        }

        // As in the toolbar: only once the photo is turned, and only if nothing in the file gets lost
        function test_offersToSaveARotation() {
            TestServices.checkRotation("beach.jpg");
            verify(!root.rightClickMenu(this, window).includes("Save Rotation"));
            root.closeMenu(this, window);

            TestServices.viewTransform.rotateClockwise();
            verify(root.rightClickMenu(this, window).includes("Save Rotation"));
            root.closeMenu(this, window);

            TestServices.checkRotation("beach.webp");
            const shown = root.rightClickMenu(this, window);
            verify(!shown.includes("Save Rotation"));
            verify(shown.includes("Rotate Left"));  // the view still turns
        }

        // A dropped web image: a spinner while it loads, the reason if it cannot be shown
        function test_showsADroppedImageOnItsWay() {
            const busy = findChild(window, "mediaBusy");
            const error = findChild(window, "mediaError");

            TestServices.showDroppedImageLoading();

            tryVerify(() => busy.visible);
            verify(!error.visible);
            TestServices.showDroppedImageFailed();
            tryVerify(() => error.visible);
            verify(!busy.visible);
            compare(error.text, "Cannot open lake.png");
            compare(error.explanation, "The dropped address is not a photo or video.");
            compare(error.icon.name, "data-error");
            TestServices.showLocalPhoto();
            tryVerify(() => !error.visible);
        }
    }

    // Opened from another page while logged in: Back leads there, so no Home
    TestCase {
        name: "ViewerPageWithBack"
        when: windowShown

        property Kirigami.ApplicationWindow window: null

        function initTestCase() {
            window = windowComponent.createObject(root, {connection: TestServices.deleterConnection,
                                                         behindAnotherPage: true});
        }

        function cleanupTestCase() {
            window.destroy();
        }

        function test_noHomeWhereBackIs() {
            tryVerify(() => window.pageStack.currentItem instanceof ViewerPage);
            TestServices.showLocalPhoto();
            const home = findChild(window, "homeButton");

            verify(home !== null);
            verify(!home.visible);
        }

        // Back looks like Previous: a line between them.
        function test_aLineKeepsBackApartFromPrevious() {
            const line = findChild(window, "stepsSeparator");
            verify(!line.visible);

            TestServices.browsePhotos(2);

            tryVerify(() => line.visible && line.height > 0);
            wait(200);  // laid out
            const place = item => item.mapToItem(window.contentItem, 0, 0).x;
            verify(place(line) + line.width < place(findChild(window, "previousButton")));
            TestServices.stopBrowsing();
        }

        // From the first item on, also as the page opens on it, and however long the number gets
        function test_thePositionIsAsFarFromBothSteps() {
            TestServices.browsePhotos(10);
            tryVerify(() => TestServices.navigator.canGoToNext);
            window.pageStack.pop();
            window.pageStack.push(window.viewer);
            const page = window.pageStack.currentItem;
            const place = item => item.mapToItem(window.contentItem, 0, 0).x;
            tryVerify(() => findChild(page.globalToolBarItem, "nextButton")?.visible === true);
            const previous = findChild(page.globalToolBarItem, "previousButton");
            const title = findChild(page.globalToolBarItem, "pageTitle");
            const next = findChild(page.globalToolBarItem, "nextButton");
            for (let step = 1; step <= 10; ++step) {
                compare(title.text, `${step} of 10`);
                wait(100);  // laid out
                const margin = Kirigami.Units.mediumSpacing;
                verify(!title.truncated);
                fuzzyCompare(place(title) - place(previous) - previous.width, margin, 1);
                fuzzyCompare(place(next) - place(title) - title.contentWidth, margin, 1);
                TestServices.navigator.goToNext();
            }
            TestServices.stopBrowsing();
        }
    }

    // Logged in as a user an admin let delete
    TestCase {
        name: "ViewerPageForADeleter"
        when: windowShown

        property Kirigami.ApplicationWindow window: null

        SignalSpy {
            id: deleteRequests

            signalName: "deleteRequested"
        }

        SignalSpy {
            id: trashRequests

            signalName: "trashRequested"
        }

        SignalSpy {
            id: libraryRequests

            signalName: "libraryRequested"
        }

        SignalSpy {
            id: copyRequests

            signalName: "copyRequested"
        }

        function initTestCase() {
            tryVerify(() => TestServices.deleterConnection.mayDeleteMedia);
            TestServices.showLibraryPhoto();
            window = windowComponent.createObject(root, {connection: TestServices.deleterConnection});
            deleteRequests.target = window.pageStack.currentItem;
            trashRequests.target = window.pageStack.currentItem;
            copyRequests.target = window.pageStack.currentItem;
        }

        function cleanupTestCase() {
            window.destroy();
            TestServices.showLocalPhoto();
        }

        function cleanup() {
            root.closeMenu(this, window);
            TestServices.showLibraryPhoto();
            deleteRequests.clear();
            trashRequests.clear();
            libraryRequests.clear();
            copyRequests.clear();
        }

        function test_offersToDeleteALibraryItem() {
            const texts = root.rightClickMenu(this, window);

            compare(texts[texts.length - 1], "Delete…");
            const menu = root.openedMenu(this, window);
            let deleteItem = null;
            for (let index = 0; index < menu.count; ++index) {
                deleteItem = menu.itemAt(index).text === "Delete…" ? menu.itemAt(index) : deleteItem;
            }
            mouseClick(deleteItem);
            compare(deleteRequests.count, 1);  // the window asks before anything is deleted
        }

        function test_theDeleteKeyAsksToo() {
            window.requestActivate();
            tryVerify(() => window.active);

            keyClick(Qt.Key_Delete);

            compare(deleteRequests.count, 1);
        }

        function test_ctrlCCopies() {
            window.requestActivate();
            tryVerify(() => window.active);

            keyClick(Qt.Key_C, Qt.ControlModifier);

            compare(copyRequests.count, 1);
        }

        // Its keys are the viewer's only while it shows; else Delete would delete the item behind another page.
        function test_noKeysWhileAnotherPageCoversIt() {
            window.pageStack.push(coveringPage);
            tryVerify(() => !(window.pageStack.currentItem instanceof ViewerPage));
            window.requestActivate();
            tryVerify(() => window.active);

            keyClick(Qt.Key_Delete);
            keyClick(Qt.Key_C, Qt.ControlModifier);

            compare(deleteRequests.count, 0);
            compare(copyRequests.count, 0);
            window.pageStack.pop();
            tryVerify(() => window.pageStack.currentItem instanceof ViewerPage);
            keyClick(Qt.Key_Delete);
            compare(deleteRequests.count, 1);
        }

        // A file opened at the start has no Back: Home, in its place, leads to the library; no menu entry for it.
        function test_homeLeadsToTheLibrary() {
            const page = window.pageStack.currentItem;
            const home = findChild(window, "homeButton");
            libraryRequests.target = page;
            TestServices.showLocalPhoto();

            tryVerify(() => home.visible);
            // First in the header, where Back is; layouts place their items a frame later, hence the waiting
            tryVerify(() => home.mapToItem(window.contentItem, 0, 0).x < home.width);
            compare(home.display, Controls.AbstractButton.IconOnly);
            const title = findChild(window, "pageTitle");
            page.title = "2 of 5";  // the position, as a folder gives it
            compare(title.text, "2 of 5");
            verify(title.visible);
            tryVerify(() => title.mapToItem(home, 0, 0).x >= home.width);  // after it
            mouseClick(home);
            compare(libraryRequests.count, 1);
            verify(!page.actions.some(action => action.text === "Library"));
        }

        // The server is on another computer: a photo is downloaded first, a video would be too large.
        function test_sharesPhotosButNoVideos() {
            const share = window.pageStack.currentItem.actions.find(action => action.text === "Share");
            tryVerify(() => share.visible);

            TestServices.showLibraryVideo();

            tryVerify(() => window.pageStack.currentItem.showsVideo);
            verify(!share.visible);
        }

        // Neither greyed out nor there; no separator is left without its group either.
        function test_aVideoIsNotOfferedWhatItCannotDo() {
            TestServices.showLibraryVideo();
            tryVerify(() => window.pageStack.currentItem.showsVideo);

            compare(root.rightClickMenu(this, window), ["Download…", "Delete…"]);
            const menu = root.openedMenu(this, window);
            let separators = 0;
            for (let index = 0; index < menu.count; ++index) {
                separators += menu.itemAt(index).visible && !menu.itemAt(index).text ? 1 : 0;
            }
            compare(separators, 1);
            const actions = window.pageStack.currentItem.actions;
            for (const text of ["Rotate Left", "Rotate Right", "Fit", "Actual Size", "Save Rotation"]) {
                verify(!actions.find(action => action.text === text).visible, text);
            }
        }

        // Shown at the start only for a local file; a library item is shown after the library, with Back.
        function test_noHomeForALibraryItem() {
            verify(!findChild(window, "homeButton").visible);
        }

        function test_offersNoTrashForALibraryItem() {
            verify(!root.rightClickMenu(this, window).includes("Move to Trash"));
        }

        // A local file is not the server's to delete: the Delete key moves it to the trash.
        function test_aLocalFileGoesToTheTrashInstead() {
            TestServices.showLocalPhoto();

            const texts = root.rightClickMenu(this, window);
            verify(!texts.includes("Delete…"));
            compare(texts[texts.length - 1], "Move to Trash");
            root.closeMenu(this, window);
            window.requestActivate();
            tryVerify(() => window.active);
            keyClick(Qt.Key_Delete);
            compare(deleteRequests.count, 0);
            compare(trashRequests.count, 1);
        }
    }

    // A library photo with two variants
    TestCase {
        name: "ViewerPageVariants"
        when: windowShown

        property Kirigami.ApplicationWindow window: null
        readonly property Item button: findChild(window, "variantsButton")
        readonly property Controls.Popup menu: findChild(window, "variantsMenu")

        SignalSpy {
            id: regrouped

            target: TestServices.variants
            signalName: "regrouped"
        }

        function initTestCase() {
            tryVerify(() => TestServices.deleterConnection.mayDeleteMedia);
            TestServices.showLibraryPhoto();
            window = windowComponent.createObject(root, {connection: TestServices.deleterConnection});
            tryVerify(() => window.pageStack.currentItem.width > 0);
        }

        function cleanupTestCase() {
            window.destroy();
            TestServices.showLocalPhoto();
        }

        function init() {
            TestServices.showLibraryPhoto();
            TestServices.showVariants();
            tryVerify(() => button.visible);
            window.requestActivate();
            tryVerify(() => window.active);
            regrouped.clear();
        }

        function cleanup() {
            window.pageStack.currentItem.videoFullScreen = false;
            TestServices.showNoVariants();
            tryVerify(() => !menu.visible);
        }

        function inMenu(name: string): Item {
            return findChild(menu.contentItem, name);
        }

        function openMenu() {
            mouseClick(button);
            tryVerify(() => menu.opened && inMenu("variant_2") !== null);
            tryVerify(() => inMenu("variant_2").width > 0 && inMenu("unlink_2").width > 0);
        }

        function test_onlyWithVariants() {
            TestServices.showNoVariants();

            verify(!button.visible);
        }

        function test_opensAndCloses() {
            verify(!menu.visible);
            openMenu();
            compare(inMenu("variant_0").text, "photo_21.jpg");
            verify(inMenu("variant_0").parent.current);
            verify(!inMenu("variant_1").parent.current);

            mouseClick(button);
            tryVerify(() => !menu.visible);
            openMenu();
            keyClick(Qt.Key_Escape);
            tryVerify(() => !menu.visible);
            openMenu();
            const mediaArea = findChild(window, "mediaArea");
            mouseClick(mediaArea, 5, 5);
            tryVerify(() => !menu.visible);
            verify(button.visible);
        }

        function test_whatStandsOnAMiniature() {
            openMenu();

            verify(!findChild(inMenu("variant_0"), "videoBadge").visible);
            const badge = findChild(inMenu("variant_2"), "videoBadge");
            verify(badge.visible);
            compare(badge.text, "1:02");
            // Unlink at the top left of the picture, the star at the top right, the length below
            const miniature = inMenu("variant_2");
            const inside = item => item.mapToItem(miniature, item.width / 2, item.height / 2);
            const unlink = inside(inMenu("unlink_2"));
            const star = inside(inMenu("putFirst_2"));
            verify(unlink.x < miniature.width / 3 && unlink.y < miniature.height / 3);
            verify(star.x > miniature.width * 2 / 3 && star.y < miniature.height / 3);
            verify(inside(badge).y > miniature.height * 2 / 3);
        }

        function test_choosesAndStaysOpen() {
            openMenu();

            mouseClick(inMenu("variant_1"));

            compare(TestServices.variants.currentRow, 1);
            verify(menu.opened);
            verify(inMenu("variant_1").parent.current);
        }

        function test_putsOneFirst() {
            openMenu();
            compare(inMenu("putFirst_0").shape, ThumbnailButton.Shape.FullStar);
            compare(inMenu("putFirst_1").shape, ThumbnailButton.Shape.EmptyStar);

            mouseClick(inMenu("putFirst_1"));

            tryCompare(regrouped, "count", 1);
            tryVerify(() => inMenu("variant_0")?.text === "photo_22.jpg");
            verify(menu.opened);
        }

        function test_unlinksOne() {
            openMenu();

            mouseClick(inMenu("unlink_1"));

            tryCompare(regrouped, "count", 1);
            compare(TestServices.variants.count, 2);
            verify(menu.opened);
        }

        // On its own, the one shown has no variants any more.
        function test_closesWhenTheShownOneIsUnlinked() {
            openMenu();

            mouseClick(inMenu("unlink_0"));

            tryVerify(() => !menu.visible);
            verify(!button.visible);
        }

        // Another one would lose them, as a step would.
        function test_unsavedTagsKeepTheShownOne() {
            openMenu();
            button.canChoose = false;

            mouseClick(inMenu("variant_1"));

            compare(TestServices.variants.currentRow, 0);
            verify(inMenu("putFirst_1").enabled && inMenu("unlink_1").enabled);  // they lose nothing
            button.canChoose = Qt.binding(() => window.pageStack.currentItem.canStep);
        }

        // The footer opens as the pointer comes to the button: it must not go from under it.
        function test_staysInPlaceWhenTheFooterOpens() {
            const place = () => button.mapToItem(window.contentItem, 0, 0);
            const before = place();
            const mediaArea = findChild(window, "mediaArea");
            mouseMove(mediaArea, mediaArea.width / 2, mediaArea.height - 5);
            wait(300);  // the footer has slid in

            compare(place(), before);
            // Above it, in the middle of the photo's area
            const footer = findChild(window, "detailsZone").footer;
            verify(footer.visible);
            verify(place().y + button.height <= footer.mapToItem(window.contentItem, 0, 0).y);
            fuzzyCompare(place().x + button.width / 2, mediaArea.mapToItem(window.contentItem, mediaArea.width / 2, 0).x, 1);
        }

        // In full screen it goes with the controls, but not while its menu is open; Escape closes only the menu.
        function test_aFullScreenVideo() {
            const page = window.pageStack.currentItem;
            TestServices.showLibraryVideo();
            page.videoFullScreen = true;
            const controls = findChild(window, "immersiveControls");
            tryVerify(() => controls.shown && button.visible);
            wait(100);  // laid out
            const bar = controls.controlsItem;
            verify(button.mapToItem(window.contentItem, 0, button.height).y <= bar.mapToItem(window.contentItem, 0, 0).y);

            openMenu();
            verify(controls.held);
            keyClick(Qt.Key_Escape);

            tryVerify(() => !menu.visible);
            verify(page.videoFullScreen);
            keyClick(Qt.Key_Escape);
            verify(!page.videoFullScreen);
        }

        function test_goesWithThePage() {
            openMenu();

            window.pageStack.push(coveringPage);

            tryVerify(() => !menu.visible);
            window.pageStack.pop();
            tryVerify(() => window.pageStack.currentItem instanceof ViewerPage);
        }

        function test_notDuringASlideshow() {
            openMenu();
            TestServices.browsePhotos(2);
            tryVerify(() => TestServices.navigator.canGoToNext);

            TestServices.slideshow.start(TestServices.slideshow.order);

            tryVerify(() => TestServices.slideshow.running);
            verify(!button.visible);
            tryVerify(() => !menu.visible);
            TestServices.slideshow.stop();
            TestServices.stopBrowsing();
        }
    }
}
