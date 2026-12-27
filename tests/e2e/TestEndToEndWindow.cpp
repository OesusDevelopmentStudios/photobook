/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <optional>
#include <utility>

#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <QApplication>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQmlEngineExtensionPlugin>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "AppManager.hpp"
#include "e2e/AppSession.hpp"
#include "e2e/EndToEndServer.hpp"
#include "utils/AppIdentity.hpp"

Q_IMPORT_QML_PLUGIN(io_github_oesusdevelopmentstudios_photobookPlugin)

namespace photobook::e2e
{

namespace
{

const QString albumTag = QStringLiteral("window_trip");
const QString libraryPage = QStringLiteral("LibraryPage");
const QString overviewPage = QStringLiteral("AlbumOverviewPage");
const QString viewerPage = QStringLiteral("ViewerPage");

QQuickItem* visibleItem(QQuickItem* parent, const QString& name)
{
    for (QQuickItem* item : parent->childItems())
    {
        if (!item->isVisible())
        {
            continue;
        }

        if (item->objectName() == name)
        {
            return item;
        }

        if (QQuickItem* found = visibleItem(item, name))
        {
            return found;
        }
    }

    return nullptr;
}

}  // namespace

// The app's own window with its AppManager, clicked through against the real server: how the pages lead to each other,
// which no other test sees. An album of three photos, and a user who sees all of them.
class TestEndToEndWindow : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void aClickOnAnAlbumOpensItsOverviewEachTime();
    void altClickOnAnAlbumOpensItsFirstPhoto();
    void offersToSaveARotationOnceTheServerAllowsIt();
    void sharingAPhotoAsksWhatTheTargetNeeds();
    void anAlbumTagLeadsBackToTheOpenOverview();
    void theTagPanesOfAPhotoAndAnAlbumAreApart();
    void anAlbumsTagLeadsToTheAlbumsWithIt();
    void eachTabShowsItsOwnSearch();
    void aClickOnAPhotoOpensItAndCtrlSelectsIt();
    void theSidebarGroupsTheMediaByYear();
    void sidebarsThatBelongTogetherShareTheirWidth();
    void changesTheSelectedAlbumsAndAsksBeforeLeaving();
    void theViewerShowsVariantsWithoutLeavingItsPlace();
    void aVariantStaysOnScreenWhenItsTileGoes();
    void linksTheSelectedPhotosFromTheMenu();
    void aPhotoTakenOutOfItsAlbumLosesTheTagInTheViewer();

private:
    QQuickItem* find(const QString& name) const;
    QQuickItem* currentPage() const;
    QString pageOnTop() const;
    void dragSidebarEdge(int distance);
    void click(QQuickItem* item, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    QQuickItem* gridItem(const QString& gridName, int row) const;  // by the row of its item
    void goBack();
    void waitForPage(const QString& name);

    std::optional<EndToEndServer> m_server;
    std::unique_ptr<app_manager::AppManager> m_app;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
    QQuickWindow* m_window = nullptr;
};

void TestEndToEndWindow::initTestCase()
{
    m_server = EndToEndServer::fromEnvironment();
    if (!m_server.has_value())
    {
        QSKIP("No server: run tests/e2e/run_end_to_end_tests.py");
    }

    AppSession session;
    QVERIFY(session.logIn(*m_server, userName));
    // The first makes the album, as New Album does; the others are typed into it.
    for (const QString& stem : {QStringLiteral("w_first"), QStringLiteral("w_second"), QStringLiteral("w_third")})
    {
        const bool first = stem == QLatin1String("w_first");
        const auto [state, message] =
            first ? session.upload(session.newSampleDrawing(stem, QStringLiteral("Sample Studio")),
                                   {},
                                   AppSession::NewAlbum{albumTag, {}, QStringLiteral("comic")})
                  : session.upload(session.newSampleImage(stem), {{QStringLiteral("album"), albumTag}});
        QVERIFY2(state == uploader::Uploader::FileState::Uploaded, qPrintable(message));
    }

    m_app = std::make_unique<app_manager::AppManager>();
    m_engine = std::make_unique<QQmlApplicationEngine>();
    KLocalization::setupLocalizedContext(m_engine.get());
    m_engine->setNetworkAccessManagerFactory(m_app->networkAccessFactory());
    m_engine->setInitialProperties(
        {{QStringLiteral("appManager"), QVariant::fromValue(m_app.get())}, {QStringLiteral("openedAtStart"), false}});
    m_engine->loadFromModule(utils::qmlModuleUri, QStringLiteral("Main"));
    QVERIFY(!m_engine->rootObjects().isEmpty());
    m_window = qobject_cast<QQuickWindow*>(m_engine->rootObjects().first());
    QVERIFY(m_window != nullptr);
    QVERIFY(QTest::qWaitForWindowExposed(m_window));

    connection::Connection& connection = *m_app->connection();
    connection.checkServer(m_server->url.toString());
    QTRY_COMPARE_WITH_TIMEOUT(connection.state(), connection::Connection::State::ServerFound, answerTimeout);
    connection.logIn(userName, m_server->password);
    QTRY_COMPARE_WITH_TIMEOUT(connection.state(), connection::Connection::State::LoggedIn, answerTimeout);
}

void TestEndToEndWindow::cleanupTestCase()
{
    delete m_window;  // before what it shows
    m_engine.reset();
    m_app.reset();
}

// The Albums tab on show
void TestEndToEndWindow::init()
{
    QMetaObject::invokeMethod(m_window, "showLibraryNow");
    m_app->libraryView()->tabs()->setCurrent(1);
    waitForPage(libraryPage);
    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("albumGrid"), 0) != nullptr, answerTimeout);
}

QQuickItem* TestEndToEndWindow::find(const QString& name) const
{
    return visibleItem(currentPage(), name);
}

QQuickItem* TestEndToEndWindow::currentPage() const
{
    return m_window->property("pageStack").value<QObject*>()->property("currentItem").value<QQuickItem*>();
}

QString TestEndToEndWindow::pageOnTop() const
{
    return QString::fromLatin1(currentPage()->metaObject()->className()).section(u'_', 0, 0);
}

QQuickItem* TestEndToEndWindow::gridItem(const QString& gridName, int row) const
{
    QQuickItem* grid = find(gridName);
    QQuickItem* item = nullptr;
    if (grid != nullptr)
    {
        QMetaObject::invokeMethod(grid, "tileAt", Q_RETURN_ARG(QQuickItem*, item), Q_ARG(int, row));
    }

    return item;
}

void TestEndToEndWindow::click(QQuickItem* item, Qt::KeyboardModifiers modifiers)
{
    QVERIFY(item != nullptr);
    const QPointF centre = item->mapToScene({item->width() / 2, item->height() / 2});
    QTest::mouseClick(m_window, Qt::LeftButton, modifiers, centre.toPoint());
}

void TestEndToEndWindow::dragSidebarEdge(int distance)
{
    const QQuickItem* edge = find(QStringLiteral("sidebarEdge"));
    QVERIFY(edge != nullptr);
    const QPoint start = edge->mapToScene({edge->width() / 2, edge->height() / 2}).toPoint();
    QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(m_window, start + QPoint(distance / 2, 0));
    QTest::mouseMove(m_window, start + QPoint(distance, 0));
    QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, start + QPoint(distance, 0));
}

// With the arrow at the left of the header, which is as high as the arrow is wide
void TestEndToEndWindow::goBack()
{
    const int middleOfTheHeader = static_cast<int>(currentPage()->mapToScene({}).y() / 2);
    QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, {middleOfTheHeader, middleOfTheHeader});
}

// A page slides in: until it stands still, a click could miss.
void TestEndToEndWindow::waitForPage(const QString& name)
{
    QTRY_COMPARE_WITH_TIMEOUT(pageOnTop(), name, answerTimeout);
    QPointF place;
    QTRY_VERIFY(place == std::exchange(place, currentPage()->mapToScene({})) && place.x() == 0);
}

void TestEndToEndWindow::aClickOnAnAlbumOpensItsOverviewEachTime()
{
    // Back keeps the page out of sight: opened again, it must show again.
    for (int round = 0; round < 3; ++round)
    {
        click(gridItem(QStringLiteral("albumGrid"), 0));
        waitForPage(overviewPage);
        QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("albumGrid"), 2) != nullptr, answerTimeout);
        QTRY_VERIFY(find(QStringLiteral("tag_album:") + albumTag) != nullptr);

        goBack();
        waitForPage(libraryPage);
    }
}

void TestEndToEndWindow::altClickOnAnAlbumOpensItsFirstPhoto()
{
    // Also after its overview was open
    click(gridItem(QStringLiteral("albumGrid"), 0));
    waitForPage(overviewPage);
    goBack();
    waitForPage(libraryPage);

    click(gridItem(QStringLiteral("albumGrid"), 0), Qt::AltModifier);

    waitForPage(viewerPage);
    QTRY_COMPARE(m_app->viewer()->fileName(), QStringLiteral("w_first.png"));
    QCOMPARE(m_app->viewer()->software(), QStringLiteral("Sample Studio"));
    goBack();
    waitForPage(libraryPage);
}

// The PNG of the album: only the server knows whether its pixels can be turned without loss.
void TestEndToEndWindow::offersToSaveARotationOnceTheServerAllowsIt()
{
    const media_actions::MediaActions& actions = *m_app->mediaActions();
    click(gridItem(QStringLiteral("albumGrid"), 0), Qt::AltModifier);
    waitForPage(viewerPage);
    QTRY_COMPARE(m_app->viewer()->fileName(), QStringLiteral("w_first.png"));
    QVERIFY(!actions.isRotationSavable());

    m_app->viewTransform()->rotateClockwise();
    QTRY_VERIFY_WITH_TIMEOUT(actions.isRotationSavable(), answerTimeout);

    m_app->saveCurrentRotation();
    QTRY_COMPARE_WITH_TIMEOUT(m_app->viewTransform()->rotationAngle(), 0, answerTimeout);
    QVERIFY(!actions.isRotationSavable());  // the changed file is another one to ask about

    m_app->viewTransform()->rotateCounterclockwise();
    QTRY_VERIFY_WITH_TIMEOUT(actions.isRotationSavable(), answerTimeout);
    goBack();
    waitForPage(libraryPage);
}

// Bluetooth asks for the device first, so nothing is sent.
void TestEndToEndWindow::sharingAPhotoAsksWhatTheTargetNeeds()
{
    click(gridItem(QStringLiteral("albumGrid"), 0), Qt::AltModifier);
    waitForPage(viewerPage);
    QTRY_COMPARE(m_app->viewer()->fileName(), QStringLiteral("w_first.png"));
    QSignalSpy ready(m_app->mediaActions(), &media_actions::MediaActions::shareReady);

    QMetaObject::invokeMethod(currentPage(), "shareRequested", Q_ARG(QString, QStringLiteral("bluetoothplugin")));

    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, answerTimeout);
    QVERIFY(QFile::exists(ready.first().at(1).toUrl().toLocalFile()));
    const auto shareDialog = [this] { return visibleItem(m_window->contentItem(), QStringLiteral("jobView")); };
    QTRY_VERIFY(shareDialog() != nullptr);

    QTest::keyClick(m_window, Qt::Key_Escape);

    QTRY_VERIFY(shareDialog() == nullptr);
    QCOMPARE(pageOnTop(), viewerPage);
    goBack();
    waitForPage(libraryPage);
}

// Album, photo, album tag: back in the same overview, with the photo highlighted; then Back leads out of it.
void TestEndToEndWindow::anAlbumTagLeadsBackToTheOpenOverview()
{
    click(gridItem(QStringLiteral("albumGrid"), 0));
    waitForPage(overviewPage);
    const QQuickItem* overview = currentPage();
    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("albumGrid"), 1) != nullptr, answerTimeout);
    click(gridItem(QStringLiteral("albumGrid"), 1));
    waitForPage(viewerPage);
    const QString tag = QStringLiteral("tag_album:") + albumTag;
    QTRY_VERIFY_WITH_TIMEOUT(find(tag) != nullptr, answerTimeout);

    click(find(tag));

    waitForPage(overviewPage);
    QCOMPARE(currentPage(), overview);
    const auto highlighted = [this](int index) {
        const QQuickItem* tile = gridItem(QStringLiteral("albumGrid"), index);
        return tile != nullptr && tile->property("highlighted").toBool();
    };
    QTRY_VERIFY_WITH_TIMEOUT(highlighted(1), answerTimeout);
    QVERIFY(!highlighted(0));
    goBack();
    waitForPage(libraryPage);
}

void TestEndToEndWindow::theTagPanesOfAPhotoAndAnAlbumAreApart()
{
    click(gridItem(QStringLiteral("albumGrid"), 0));
    waitForPage(overviewPage);
    QTRY_VERIFY(find(QStringLiteral("albumTagsToggle")) != nullptr);
    click(find(QStringLiteral("albumTagsToggle")));
    QTRY_VERIFY(find(QStringLiteral("albumSidebar")) == nullptr);

    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("albumGrid"), 0) != nullptr, answerTimeout);
    click(gridItem(QStringLiteral("albumGrid"), 0));
    waitForPage(viewerPage);
    QTRY_VERIFY_WITH_TIMEOUT(find(QStringLiteral("tag_album:") + albumTag) != nullptr, answerTimeout);  // still open
    goBack();
    waitForPage(overviewPage);
    QVERIFY(find(QStringLiteral("albumSidebar")) == nullptr);
    click(find(QStringLiteral("albumTagsToggle")));
    QTRY_VERIFY(find(QStringLiteral("albumSidebar")) != nullptr);
}

// A click on one of the album's own tags in its overview: the albums with it, in an album tab
void TestEndToEndWindow::anAlbumsTagLeadsToTheAlbumsWithIt()
{
    click(gridItem(QStringLiteral("albumGrid"), 0));
    waitForPage(overviewPage);
    QTRY_VERIFY_WITH_TIMEOUT(find(QStringLiteral("tag_category:comic")) != nullptr, answerTimeout);

    click(find(QStringLiteral("tag_category:comic")));

    waitForPage(libraryPage);
    QCOMPARE(m_app->libraryView()->tabs()->currentKind(), library::LibraryTabs::Kind::Albums);
    QCOMPARE(m_app->albums()->searchText(), QStringLiteral("category:comic"));
    QTRY_VERIFY_WITH_TIMEOUT(!m_app->albums()->isLoading(), answerTimeout);
    bool found = false;
    for (int row = 0; row < m_app->albums()->count(); ++row)
    {
        found = found || m_app->albums()->albumAt(row)->tag == albumTag;
    }

    QVERIFY(found);
    m_app->albums()->search({});  // for the other tests
}

// Text typed without searching it is no tab's.
void TestEndToEndWindow::eachTabShowsItsOwnSearch()
{
    const auto type = [this](const QString& field, const QString& text) {
        find(field)->forceActiveFocus();
        for (const QChar letter : text)
        {
            QTest::keyClick(m_window, letter.toLatin1());
        }
    };
    // In the header, which is no child of the page
    const auto showTab = [this](int row) {
        click(visibleItem(m_window->contentItem(), QStringLiteral("tab_%1").arg(row)));
    };
    const auto shownText = [this](const QString& field) {
        const bool shown = QTest::qWaitFor([&]() { return find(field) != nullptr; });
        return shown ? find(field)->property("text").toString() : QStringLiteral("(not shown)");
    };
    const QString albumSearch = QStringLiteral("albumSearch");
    const QString mediaSearch = QStringLiteral("mediaSearch");
    type(albumSearch, albumTag);
    QTest::keyClick(m_window, Qt::Key_Return);
    QTRY_COMPARE(m_app->albums()->searchText(), albumTag);
    type(albumSearch, QStringLiteral("x"));

    showTab(0);
    const QString mediaSearchAtFirst = shownText(mediaSearch);
    type(mediaSearch, QStringLiteral("y"));
    showTab(1);
    const QString albumSearchAgain = shownText(albumSearch);
    showTab(0);

    QCOMPARE(mediaSearchAtFirst, QString());
    QCOMPARE(albumSearchAgain, albumTag);
    QCOMPARE(shownText(mediaSearch), QString());
    showTab(1);
    m_app->albums()->search({});  // for the other tests
}

// The media tab: a click opens the photo, and Back leads to the grid again
void TestEndToEndWindow::aClickOnAPhotoOpensItAndCtrlSelectsIt()
{
    click(visibleItem(m_window->contentItem(), QStringLiteral("tab_0")));
    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("mediaGrid"), 2) != nullptr, answerTimeout);
    const QString second = m_app->library()->mediaAt(1)->originalFilename;

    click(gridItem(QStringLiteral("mediaGrid"), 1));
    waitForPage(viewerPage);
    QTRY_COMPARE(m_app->viewer()->fileName(), second);
    goBack();
    waitForPage(libraryPage);
    QTRY_VERIFY(gridItem(QStringLiteral("mediaGrid"), 2) != nullptr);
    click(gridItem(QStringLiteral("mediaGrid"), 2), Qt::ControlModifier);

    QTRY_VERIFY(m_app->library()->isSelecting());
    QCOMPARE(m_app->library()->selectedCount(), 1);
    m_app->library()->stopSelecting();  // for the other tests
}

// The tab keeps it; a random order has no groups to choose.
void TestEndToEndWindow::theSidebarGroupsTheMediaByYear()
{
    click(visibleItem(m_window->contentItem(), QStringLiteral("tab_0")));
    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("mediaGrid"), 0) != nullptr, answerTimeout);

    click(find(QStringLiteral("groupByYear")));

    QTRY_COMPARE(m_app->library()->grouping(), library::Library::Grouping::Year);
    const QString year = QString::number(m_app->library()->mediaAt(0)->takenAt.date().year());
    const auto firstHeading = [this]() {
        QQuickItem* heading = nullptr;
        QMetaObject::invokeMethod(find(QStringLiteral("mediaGrid")),
                                  "itemAtCell",
                                  Q_RETURN_ARG(QQuickItem*, heading),
                                  Q_ARG(QPoint, QPoint(0, 0)));
        return heading != nullptr ? heading->property("heading").toString() : QString();
    };
    QTRY_COMPARE(firstHeading(), year);
    QCOMPARE(m_app->libraryView()->tabs()->at(0).group, QStringLiteral("year"));
    QVERIFY(find(QStringLiteral("sortRandomlyAction")) == nullptr);
    click(find(QStringLiteral("sortRandomly")));
    QTRY_COMPARE(m_app->library()->order(), library::Library::Order::Random);
    QTRY_VERIFY(find(QStringLiteral("sortRandomlyAction")) != nullptr);
    QTRY_VERIFY(find(QStringLiteral("groupByYear")) == nullptr);

    m_app->library()->setOrder(library::Library::Order::NewestFirst);  // for the other tests
    m_app->library()->setGrouping(library::Library::Grouping::None);
}

// The library's tabs one width, the tag panes of an album and its photos another, Settings its own
void TestEndToEndWindow::sidebarsThatBelongTogetherShareTheirWidth()
{
    m_window->resize(1400, m_window->height());  // room for wider ones
    // Where the sidebar ends
    const auto edgePlace = [this]() {
        const QQuickItem* edge = find(QStringLiteral("sidebarEdge"));
        return edge != nullptr ? edge->parentItem()->mapToScene({}).x() : -1;
    };
    QTRY_COMPARE(currentPage()->width(), 1400);
    const qreal first = edgePlace();

    dragSidebarEdge(40);

    QTRY_COMPARE(edgePlace(), first + 40);
    click(visibleItem(m_window->contentItem(), QStringLiteral("tab_0")));
    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("mediaGrid"), 0) != nullptr, answerTimeout);
    QTRY_COMPARE(edgePlace(), first + 40);

    m_app->libraryView()->tabs()->setCurrent(1);
    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("albumGrid"), 0) != nullptr, answerTimeout);
    click(gridItem(QStringLiteral("albumGrid"), 0));
    waitForPage(overviewPage);
    QTRY_COMPARE(edgePlace(), first);
    dragSidebarEdge(70);
    QTRY_COMPARE(edgePlace(), first + 70);
    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("albumGrid"), 0) != nullptr, answerTimeout);
    click(gridItem(QStringLiteral("albumGrid"), 0));
    waitForPage(viewerPage);
    QTRY_COMPARE_WITH_TIMEOUT(edgePlace(), first + 70, answerTimeout);

    QMetaObject::invokeMethod(m_window, "showServerPage");
    waitForPage(QStringLiteral("SettingsPage"));
    QTRY_VERIFY(edgePlace() > 0);
    QVERIFY(edgePlace() < first);
    goBack();
    waitForPage(viewerPage);
}

// Ctrl+click selects; the changes are applied from the sidebar, or Escape asks about them first.
void TestEndToEndWindow::changesTheSelectedAlbumsAndAsksBeforeLeaving()
{
    library::Albums& albums = *m_app->albums();
    tag_editor::BulkAlbumEditor& editor = *m_app->bulkAlbumEditor();
    const auto inWindow = [this](const QString& name) { return visibleItem(m_window->contentItem(), name); };
    const auto tagsOfTheTrip = [&albums]() {
        for (int row = 0; row < albums.count(); ++row)
        {
            if (albums.albumAt(row)->tag == albumTag)
            {
                return albums.albumAt(row)->tags;
            }
        }

        return QStringList();
    };
    albums.search(albumTag);
    QTRY_VERIFY_WITH_TIMEOUT(!albums.isLoading() && albums.count() == 1, answerTimeout);
    QTRY_VERIFY(gridItem(QStringLiteral("albumGrid"), 0) != nullptr);

    click(gridItem(QStringLiteral("albumGrid"), 0), Qt::ControlModifier);

    QTRY_VERIFY(albums.isSelecting());
    QCOMPARE(pageOnTop(), libraryPage);
    QCOMPARE(editor.itemCount(), 1);
    QVERIFY(!inWindow(QStringLiteral("tab_0"))->isEnabled());
    QTRY_VERIFY_WITH_TIMEOUT(find(QStringLiteral("tagField_general")) != nullptr, answerTimeout);
    QVERIFY(editor.addTag(QStringLiteral("general"), QStringLiteral("window sunny")));
    QTRY_VERIFY(find(QStringLiteral("applyToAll"))->isEnabled());
    click(find(QStringLiteral("applyToAll")));
    QTRY_VERIFY_WITH_TIMEOUT(tagsOfTheTrip().contains(QStringLiteral("general:window_sunny")), answerTimeout);
    QVERIFY(albums.isSelecting() && !editor.hasChanges());

    // Not applied yet: Escape asks, and Discard goes on.
    QVERIFY(editor.removeTag(QStringLiteral("general:window_sunny")));
    QTest::keyClick(m_window, Qt::Key_Escape);
    QObject* dialog = nullptr;
    QTRY_VERIFY((dialog = m_window->findChild<QObject*>(QStringLiteral("unsavedChanges"))) != nullptr &&
                dialog->property("opened").toBool());
    QVERIFY(albums.isSelecting());
    QMetaObject::invokeMethod(dialog, "discarded");
    QTRY_VERIFY(!albums.isSelecting());
    QVERIFY(!editor.hasChanges());
    QCOMPARE(albums.selectedCount(), 0);
    QVERIFY(tagsOfTheTrip().contains(QStringLiteral("general:window_sunny")));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(inWindow(QStringLiteral("tab_0"))->isEnabled());

    // Nothing to ask about
    click(gridItem(QStringLiteral("albumGrid"), 0), Qt::ControlModifier);
    QTRY_VERIFY(albums.isSelecting());
    QTest::keyClick(m_window, Qt::Key_Escape);
    QTRY_VERIFY(!albums.isSelecting());
    albums.search({});  // for the other tests
}

// Three linked photos in a search that finds two of them: one tile, which follows every change.
void TestEndToEndWindow::theViewerShowsVariantsWithoutLeavingItsPlace()
{
    library::Library& media = *m_app->library();
    library::Variants& variants = *m_app->variants();
    const QString first = QStringLiteral("v_first.png");
    const QString second = QStringLiteral("v_second.png");
    const QString unfound = QStringLiteral("v_unfound.png");
    AppSession session;
    QVERIFY(session.logIn(*m_server, userName));
    for (const QString& stem : {QStringLiteral("v_first"), QStringLiteral("v_second"), QStringLiteral("v_unfound")})
    {
        const QString tag =
            stem == QLatin1String("v_unfound") ? QStringLiteral("window_other") : QStringLiteral("window_set");
        const auto [state, message] = session.upload(session.newSampleImage(stem), {{QStringLiteral("general"), tag}});
        QVERIFY2(state == uploader::Uploader::FileState::Uploaded, qPrintable(message));
    }

    QHash<QString, int> ids;
    for (const QString& tag : {QStringLiteral("general:window_set"), QStringLiteral("general:window_other")})
    {
        for (const server_client::Media& item : session.search(tag))
        {
            ids.insert(item.originalFilename, item.id);
        }
    }

    auto linking = m_app->connection()->loggedInClient()->linkVariants({ids[first], ids[second], ids[unfound]});
    QTRY_VERIFY_WITH_TIMEOUT(linking.isFinished(), answerTimeout);
    QVERIFY(linking.result().has_value());

    const auto tile = [&media]() { return media.count() == 1 ? media.mediaAt(0)->originalFilename : QString(); };
    const auto shown = [this]() { return m_app->viewer()->fileName(); };
    click(visibleItem(m_window->contentItem(), QStringLiteral("tab_0")));
    media.search(QStringLiteral("general:window_set"));
    QTRY_COMPARE_WITH_TIMEOUT(tile(), first, answerTimeout);
    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("mediaGrid"), 0) != nullptr, answerTimeout);
    click(gridItem(QStringLiteral("mediaGrid"), 0));
    waitForPage(viewerPage);
    QTRY_COMPARE_WITH_TIMEOUT(variants.count(), 3, answerTimeout);
    QCOMPARE(variants.currentRow(), 0);

    click(find(QStringLiteral("variantsButton")));
    const auto inMenu = [this](const QString& name) { return visibleItem(m_window->contentItem(), name); };
    QTRY_VERIFY(inMenu(QStringLiteral("variant_2")) != nullptr);
    // Unsaved tags would be lost.
    m_app->tagEditor()->startEditing();
    QVERIFY(m_app->tagEditor()->addTag(QStringLiteral("general"), QStringLiteral("window_unsaved")));
    click(inMenu(QStringLiteral("variant_2")));
    QCOMPARE(variants.currentRow(), 0);
    m_app->tagEditor()->cancel();
    click(inMenu(QStringLiteral("variant_2")));
    QTRY_COMPARE_WITH_TIMEOUT(shown(), unfound, answerTimeout);
    QCOMPARE(variants.currentRow(), 2);
    QCOMPARE(m_app->navigator()->currentIndex(), 0);

    QSignalSpy placed(&media, &library::Library::variantsPlaced);
    variants.putFirst(1);
    QTRY_COMPARE_WITH_TIMEOUT(placed.size(), 1, answerTimeout);
    QCOMPARE(tile(), second);
    QCOMPARE(shown(), unfound);

    // The first one goes, and with it its tile: the next that the search finds takes its place.
    variants.choose(0);
    QTRY_COMPARE_WITH_TIMEOUT(shown(), second, answerTimeout);
    m_app->deleteCurrentMedia();
    QTRY_COMPARE_WITH_TIMEOUT(placed.size(), 2, answerTimeout);
    QCOMPARE(tile(), first);
    QTRY_COMPARE_WITH_TIMEOUT(shown(), first, answerTimeout);

    // On its own, the unfound one stays on screen; deleted, it leaves the tile's photo there.
    QCOMPARE(variants.count(), 2);
    variants.choose(1);
    QTRY_COMPARE_WITH_TIMEOUT(shown(), unfound, answerTimeout);
    variants.unlink(1);
    QTRY_COMPARE_WITH_TIMEOUT(placed.size(), 3, answerTimeout);
    QCOMPARE(tile(), first);
    QCOMPARE(shown(), unfound);
    m_app->deleteCurrentMedia();
    QTRY_COMPARE_WITH_TIMEOUT(shown(), first, answerTimeout);
    QCOMPARE(tile(), first);
    QCOMPARE(pageOnTop(), viewerPage);

    media.search({});  // for the other tests
}

// The search finds only one of the linked photos: deleted, it leaves the other on screen, not the next tile's.
void TestEndToEndWindow::aVariantStaysOnScreenWhenItsTileGoes()
{
    library::Library& media = *m_app->library();
    AppSession session;
    QVERIFY(session.logIn(*m_server, userName));
    QHash<QString, int> ids;
    for (const QString& stem : {QStringLiteral("t_other"), QStringLiteral("t_found"), QStringLiteral("t_unfound")})
    {
        const QString tag =
            stem == QLatin1String("t_unfound") ? QStringLiteral("window_untiled") : QStringLiteral("window_tiled");
        const auto [state, message] = session.upload(session.newSampleImage(stem), {{QStringLiteral("general"), tag}});
        QVERIFY2(state == uploader::Uploader::FileState::Uploaded, qPrintable(message));
        for (const server_client::Media& item : session.search(QStringLiteral("general:") + tag))
        {
            ids.insert(item.originalFilename, item.id);
        }
    }

    const int foundId = ids[QStringLiteral("t_found.png")];
    auto linking = m_app->connection()->loggedInClient()->linkVariants({foundId, ids[QStringLiteral("t_unfound.png")]});
    QTRY_VERIFY_WITH_TIMEOUT(linking.isFinished(), answerTimeout);
    QVERIFY(linking.result().has_value());
    click(visibleItem(m_window->contentItem(), QStringLiteral("tab_0")));
    media.search(QStringLiteral("general:window_tiled"));
    QTRY_VERIFY_WITH_TIMEOUT(media.count() == 2 && media.rowOf(foundId) >= 0, answerTimeout);
    const int row = media.rowOf(foundId);
    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("mediaGrid"), row) != nullptr, answerTimeout);
    click(gridItem(QStringLiteral("mediaGrid"), row));
    waitForPage(viewerPage);
    QTRY_COMPARE_WITH_TIMEOUT(m_app->variants()->count(), 2, answerTimeout);
    QSignalSpy placed(&media, &library::Library::variantsPlaced);

    m_app->deleteCurrentMedia();

    QTRY_COMPARE_WITH_TIMEOUT(placed.size(), 1, answerTimeout);
    QCOMPARE(media.count(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(m_app->viewer()->fileName(), QStringLiteral("t_unfound.png"), answerTimeout);
    QCOMPARE(pageOnTop(), viewerPage);
    media.search({});  // for the other tests
}

// Two tiles become one; deleted, it shows the other photo.
void TestEndToEndWindow::linksTheSelectedPhotosFromTheMenu()
{
    library::Library& media = *m_app->library();
    AppSession session;
    QVERIFY(session.logIn(*m_server, userName));
    for (const QString& stem : {QStringLiteral("l_one"), QStringLiteral("l_two")})
    {
        const auto [state, message] = session.upload(
            session.newSampleImage(stem),
            {{QStringLiteral("general"), QStringLiteral("window_linked")}, {QStringLiteral("album"), albumTag}});
        QVERIFY2(state == uploader::Uploader::FileState::Uploaded, qPrintable(message));
    }

    click(visibleItem(m_window->contentItem(), QStringLiteral("tab_0")));
    media.search(QStringLiteral("general:window_linked"));
    QTRY_VERIFY_WITH_TIMEOUT(!media.isLoading() && media.count() == 2, answerTimeout);
    const int firstId = media.mediaIdAt(0);
    const int secondId = media.mediaIdAt(1);
    QTRY_VERIFY_WITH_TIMEOUT(gridItem(QStringLiteral("mediaGrid"), 1) != nullptr, answerTimeout);
    // The album is open behind the library, and the viewer has shown the first photo.
    library::Library& album = *m_app->albumMedia();
    album.openAlbum(albumTag);
    QTRY_VERIFY_WITH_TIMEOUT(album.rowOf(firstId) >= 0 && album.rowOf(secondId) >= 0, answerTimeout);
    click(gridItem(QStringLiteral("mediaGrid"), 0));
    waitForPage(viewerPage);
    goBack();
    waitForPage(libraryPage);
    QTRY_VERIFY(gridItem(QStringLiteral("mediaGrid"), 1) != nullptr);
    click(gridItem(QStringLiteral("mediaGrid"), 1), Qt::ControlModifier);
    QTRY_VERIFY(media.isSelecting());
    click(gridItem(QStringLiteral("mediaGrid"), 0), Qt::ControlModifier);
    QTRY_COMPARE(media.selectedCount(), 2);

    const QQuickItem* tile = gridItem(QStringLiteral("mediaGrid"), 1);
    QTest::mouseClick(
        m_window, Qt::RightButton, Qt::NoModifier, tile->mapToScene({tile->width() / 2, tile->height() / 2}).toPoint());
    const auto linkEntry = [this]() -> QQuickItem* {
        const QObject* tileMenu = currentPage()->findChild<QObject*>(QStringLiteral("tileMenu"));
        QObject* menu = tileMenu->property("_desktopMenuItem").value<QObject*>();
        for (int index = 0; menu != nullptr && index < menu->property("count").toInt(); ++index)
        {
            QQuickItem* entry = nullptr;
            QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem*, entry), Q_ARG(int, index));
            if (entry != nullptr && entry->isVisible() &&
                entry->property("text").toString() == QLatin1String("Link 2 Files as Variants"))
            {
                return entry;
            }
        }

        return nullptr;
    };
    QTRY_VERIFY(linkEntry() != nullptr);
    click(linkEntry());

    QTRY_COMPARE_WITH_TIMEOUT(media.count(), 1, answerTimeout);
    QCOMPARE(media.mediaIdAt(0), firstId);
    QCOMPARE(media.mediaAt(0)->variantCount, 2);
    QCOMPARE(media.selectedCount(), 0);

    QTRY_VERIFY_WITH_TIMEOUT(album.rowOf(secondId) < 0, answerTimeout);
    QVERIFY(album.rowOf(firstId) >= 0);
    QTRY_COMPARE_WITH_TIMEOUT(m_app->variants()->count(), 2, answerTimeout);

    media.stopSelecting();
    media.deleteChosenMedia(0);

    QTRY_COMPARE_WITH_TIMEOUT(media.mediaIdAt(0), secondId, answerTimeout);
    QCOMPARE(media.mediaAt(0)->variantCount, 0);
    QTRY_VERIFY_WITH_TIMEOUT(album.rowOf(secondId) >= 0, answerTimeout);
    QVERIFY(album.rowOf(firstId) < 0);
    media.search({});  // for the other tests
}

// The viewer stays open under the album's overview, which its album tag leads to.
void TestEndToEndWindow::aPhotoTakenOutOfItsAlbumLosesTheTagInTheViewer()
{
    library::Library& media = *m_app->library();
    library::Library& album = *m_app->albumMedia();
    const QString tag = QStringLiteral("tag_album:") + albumTag;
    m_app->libraryView()->tabs()->setCurrent(0);
    media.search(QStringLiteral("album:") + albumTag);
    QTRY_VERIFY_WITH_TIMEOUT(!media.isLoading() && gridItem(QStringLiteral("mediaGrid"), 0) != nullptr, answerTimeout);
    const int photoId = media.mediaIdAt(0);
    click(gridItem(QStringLiteral("mediaGrid"), 0));
    waitForPage(viewerPage);
    QCOMPARE(m_app->currentLibraryMediaId(), photoId);
    QTRY_VERIFY_WITH_TIMEOUT(find(tag) != nullptr, answerTimeout);
    click(find(tag));
    waitForPage(overviewPage);
    QTRY_VERIFY_WITH_TIMEOUT(album.rowOf(photoId) >= 0, answerTimeout);

    album.removeChosenFromAlbum(album.rowOf(photoId));

    QTRY_VERIFY_WITH_TIMEOUT(album.rowOf(photoId) < 0, answerTimeout);
    goBack();
    waitForPage(viewerPage);
    QCOMPARE(m_app->currentLibraryMediaId(), photoId);
    QTRY_VERIFY_WITH_TIMEOUT(find(tag) == nullptr, answerTimeout);
}

}  // namespace photobook::e2e

// Nothing of the user's: its settings and caches are in a temporary folder, no session bus leads to the keyring, and it
// does not look for updates.
int main(int argc, char* argv[])
{
    const QTemporaryDir home;
    for (const char* folder : {"XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_DATA_HOME", "XDG_STATE_HOME"})
    {
        qputenv(folder, home.path().toUtf8());
    }

    qputenv("DBUS_SESSION_BUS_ADDRESS", QByteArray("unix:path=" + home.path().toUtf8() + "/no-bus"));
    QApplication application(argc, argv);
    photobook::utils::registerApplicationIdentity();
    QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    photobook::settings::Settings().setUpdateCheckEnabled(false);

    photobook::e2e::TestEndToEndWindow test;
    return QTest::qExec(&test, argc, argv);
}

#include "TestEndToEndWindow.moc"
