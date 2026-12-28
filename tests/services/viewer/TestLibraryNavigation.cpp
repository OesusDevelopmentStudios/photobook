/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

#include "Connection.hpp"
#include "Library.hpp"
#include "Navigator.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "fakes/FakeFolderScanner.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"

namespace photobook::viewer
{

namespace
{

using connection::Connection;
using fakes::FakeServer;
using library::Library;
using server_client::HttpRequest;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString mediaUrl = serverUrl + QStringLiteral("/api/v1/media");
constexpr int resultCount = 7;

}  // namespace

// The fake server finds seven images, in pages of three: rows 0-2, 3-5 and 6.
class TestLibraryNavigation : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void stepsThroughTheResultsInTheLibrarysOrder();
    void countsAgainstTheTotalOfTheResults();
    void loadsTheNextPageAhead();
    void waitsForThePageWhenSteppingPastTheLoadedResults();
    void stopsAtTheLastResult();
    void hasNoNextOneWhenTheLastPageAddsNothing();
    void wrapsAroundAtTheEndOfAllResults();
    void wrapsBackOnlyWhenAllResultsAreLoaded();
    void stopsWhenTheResultsChange();
    void leavesTheLibraryForAFile();
    void showsTheNextItemWhenTheShownOneGoes();
    void showsThePreviousOneAtTheEnd();
    void keepsTheItemWhenAnEarlierOneGoes();
    void saysWhenNothingIsLeft();
    void keepsTheItemWhenOneAppearsBeforeIt();
    void goesOnFromAnotherItemShown();
    void keepsAnItemThatIsNotInTheList();
    void returnsToTheRowFromAnotherItem();

private:
    void logInAndWaitForTheFirstPage();
    void loadAllResults();
    QList<int> requestedRows(const QSignalSpy& spy) const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Library> m_library;
    std::unique_ptr<Navigator> m_navigator;
};

void TestLibraryNavigation::init()
{
    m_navigator.reset();  // before the library it browses
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));

    m_server = std::make_shared<FakeServer>();
    m_server->answerWith("GET", mediaUrl, [](const HttpRequest& request) {
        const QString cursor = QUrlQuery(request.url).queryItemValue(QStringLiteral("cursor"));
        if (cursor == QLatin1String("after_3"))
        {
            return fakes::mediaPageJson({4, 5, 6}, QStringLiteral("after_6"));
        }

        if (cursor == QLatin1String("after_6"))
        {
            return fakes::mediaPageJson({7}, QString());
        }

        return fakes::mediaPageJson({1, 2, 3}, QStringLiteral("after_3"), resultCount);
    });

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    m_library = std::make_unique<Library>(m_connection.get());
    // No folders: library images are not in one.
    m_navigator = std::make_unique<Navigator>(std::make_unique<fakes::FakeFolderScanner>());
}

void TestLibraryNavigation::logInAndWaitForTheFirstPage()
{
    m_connection->restoreLogin();
    QTRY_COMPARE(m_library->count(), 3);
}

void TestLibraryNavigation::loadAllResults()
{
    while (m_library->hasMoreToLoad())
    {
        const int loaded = m_library->count();
        m_library->loadMore();
        QTRY_VERIFY(m_library->count() > loaded);
    }
}

// E.g. deleted: the next item takes its place, as in a file manager.
void TestLibraryNavigation::showsTheNextItemWhenTheShownOneGoes()
{
    logInAndWaitForTheFirstPage();
    loadAllResults();
    m_navigator->openLibraryMedia(m_library.get(), 2);
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);

    m_library->removeMedia({3});

    QCOMPARE(requestedRows(requested), QList<int>{2});
    QCOMPARE(m_library->mediaAt(2)->id, 4);
    QCOMPARE(m_navigator->currentIndex(), 2);
}

void TestLibraryNavigation::showsThePreviousOneAtTheEnd()
{
    logInAndWaitForTheFirstPage();
    loadAllResults();
    m_navigator->openLibraryMedia(m_library.get(), 6);
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);

    m_library->removeMedia({7});

    QCOMPARE(requestedRows(requested), QList<int>{5});
    QCOMPARE(m_library->mediaAt(5)->id, 6);
}

void TestLibraryNavigation::keepsTheItemWhenAnEarlierOneGoes()
{
    logInAndWaitForTheFirstPage();
    loadAllResults();
    m_navigator->openLibraryMedia(m_library.get(), 3);
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);

    m_library->removeMedia({1, 2});

    QVERIFY(requested.isEmpty());
    QCOMPARE(m_navigator->currentIndex(), 1);
    QCOMPARE(m_library->mediaAt(1)->id, 4);
}

void TestLibraryNavigation::saysWhenNothingIsLeft()
{
    logInAndWaitForTheFirstPage();
    loadAllResults();
    m_navigator->openLibraryMedia(m_library.get(), 0);
    QSignalSpy nothingLeft(m_navigator.get(), &Navigator::nothingLeftToShow);

    m_library->removeMedia({1, 2, 3, 4, 5, 6, 7});

    QCOMPARE(nothingLeft.size(), 1);
}

QList<int> TestLibraryNavigation::requestedRows(const QSignalSpy& spy) const
{
    QList<int> rows;
    for (const QList<QVariant>& arguments : spy)
    {
        rows.append(arguments.first().toInt());
    }

    return rows;
}

void TestLibraryNavigation::stepsThroughTheResultsInTheLibrarysOrder()
{
    logInAndWaitForTheFirstPage();
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);
    QSignalSpy filesRequested(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->openLibraryMedia(m_library.get(), 1);
    m_navigator->goToNext();
    m_navigator->goToPrevious();
    m_navigator->goToPrevious();

    QCOMPARE(requestedRows(requested), QList<int>({1, 2, 1, 0}));
    QCOMPARE(filesRequested.count(), 0);
    QVERIFY(m_navigator->isBrowsingLibrary());
    QCOMPARE(m_navigator->currentIndex(), 0);
    QVERIFY(!m_navigator->canGoToPrevious());  // the first result, and no wrap-around
}

void TestLibraryNavigation::countsAgainstTheTotalOfTheResults()
{
    logInAndWaitForTheFirstPage();
    QTRY_COMPARE(m_library->totalCount(), resultCount);

    m_navigator->openLibraryMedia(m_library.get(), 1);

    QCOMPARE(m_navigator->mediaCount(), resultCount);  // not only the loaded ones
}

// Close to the end of the loaded results, the next page is asked for before anyone steps there.
void TestLibraryNavigation::loadsTheNextPageAhead()
{
    logInAndWaitForTheFirstPage();

    m_navigator->openLibraryMedia(m_library.get(), 0);

    QTRY_COMPARE(m_library->count(), resultCount);
}

void TestLibraryNavigation::waitsForThePageWhenSteppingPastTheLoadedResults()
{
    logInAndWaitForTheFirstPage();
    m_server->holdAnswers = true;
    m_navigator->openLibraryMedia(m_library.get(), 2);  // the last loaded one; the next page is on its way
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);

    QVERIFY(m_navigator->canGoToNext());
    m_navigator->goToNext();
    QCOMPARE(requested.count(), 0);  // not loaded yet

    m_server->releaseAnswers();

    QTRY_COMPARE(requestedRows(requested), QList<int>({3}));
    QCOMPARE(m_navigator->currentIndex(), 3);
}

void TestLibraryNavigation::stopsAtTheLastResult()
{
    logInAndWaitForTheFirstPage();
    loadAllResults();

    m_navigator->openLibraryMedia(m_library.get(), resultCount - 1);

    QVERIFY(!m_navigator->canGoToNext());
    QVERIFY(m_navigator->canGoToPrevious());
}

// The last page holds only an unlinked variant, which stands beside the other already.
void TestLibraryNavigation::hasNoNextOneWhenTheLastPageAddsNothing()
{
    m_server->answerWith("GET", mediaUrl, [](const HttpRequest& request) {
        const QString variantsOf = fakes::queryValue(request, QStringLiteral("variants_of"));
        if (!variantsOf.isEmpty())
        {
            return fakes::mediaPageJson({variantsOf.toInt()}, {});
        }

        const bool lastPage = !fakes::queryValue(request, QStringLiteral("cursor")).isEmpty();
        return lastPage ? fakes::mediaPageJson({8}, {}) : fakes::mediaPageJson({1, 2}, QStringLiteral("after_2"));
    });
    m_connection->restoreLogin();
    QTRY_COMPARE(m_library->count(), 2);
    m_library->placeVariants({1, 8}, {1, 8});
    QTRY_COMPARE(m_library->count(), 3);
    m_server->holdAnswers = true;
    m_navigator->openLibraryMedia(m_library.get(), 2);
    QVERIFY(m_navigator->canGoToNext());
    QSignalSpy positionChanged(m_navigator.get(), &Navigator::positionChanged);

    m_server->releaseAnswers();

    QTRY_VERIFY(!m_navigator->canGoToNext());
    QCOMPARE(positionChanged.count(), 1);
}

// As a slideshow does
void TestLibraryNavigation::wrapsAroundAtTheEndOfAllResults()
{
    logInAndWaitForTheFirstPage();
    loadAllResults();
    m_navigator->setWrapAround(true);
    m_navigator->openLibraryMedia(m_library.get(), resultCount - 1);
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);

    m_navigator->goToNext();
    m_navigator->goToPrevious();

    QCOMPARE(requestedRows(requested), QList<int>({0, resultCount - 1}));
}

// Before the last page is in, the last result is not known.
void TestLibraryNavigation::wrapsBackOnlyWhenAllResultsAreLoaded()
{
    logInAndWaitForTheFirstPage();
    m_server->holdAnswers = true;
    m_navigator->setWrapAround(true);

    m_navigator->openLibraryMedia(m_library.get(), 0);

    QVERIFY(!m_navigator->canGoToPrevious());
    QVERIFY(m_navigator->canGoToNext());
}

void TestLibraryNavigation::stopsWhenTheResultsChange()
{
    logInAndWaitForTheFirstPage();
    m_navigator->openLibraryMedia(m_library.get(), 1);
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);
    QSignalSpy positionChanged(m_navigator.get(), &Navigator::positionChanged);

    m_library->search(QStringLiteral("summer"));
    QTRY_COMPARE(m_library->count(), 3);

    QVERIFY(!m_navigator->isBrowsingLibrary());
    QVERIFY(positionChanged.count() > 0);
    QCOMPARE(m_navigator->currentIndex(), -1);
    QVERIFY(!m_navigator->canGoToNext());
    QVERIFY(!m_navigator->canGoToPrevious());
    QCOMPARE(requested.count(), 0);  // the image on screen stays
}

void TestLibraryNavigation::leavesTheLibraryForAFile()
{
    logInAndWaitForTheFirstPage();
    m_server->holdAnswers = true;
    m_navigator->openLibraryMedia(m_library.get(), 2);  // the next page is on its way
    m_navigator->goToNext();                            // and awaited
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);

    m_navigator->openFile(QStringLiteral("/photos/beach.jpg"));
    m_server->releaseAnswers();

    QTRY_COMPARE(m_library->count(), 6);
    QVERIFY(!m_navigator->isBrowsingLibrary());
    QCOMPARE(requested.count(), 0);  // the file stays on screen
}

// As placeVariants() does with an unlinked variant
void TestLibraryNavigation::keepsTheItemWhenOneAppearsBeforeIt()
{
    logInAndWaitForTheFirstPage();
    m_navigator->openLibraryMedia(m_library.get(), 2);
    QTRY_COMPARE(m_library->count(), resultCount);
    m_server->answerWith("GET", mediaUrl, [](const HttpRequest& request) {
        return fakes::mediaPageJson({fakes::queryValue(request, QStringLiteral("variants_of")).toInt()}, {});
    });
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);

    m_library->placeVariants({1, 8}, {1, 8});

    QTRY_COMPARE(m_library->count(), resultCount + 1);
    QCOMPARE(m_navigator->currentIndex(), 3);
    QCOMPARE(m_library->mediaAt(3)->id, 3);
    QCOMPARE(requested.count(), 0);
}

// E.g. an unlinked variant that stands beside the other now
void TestLibraryNavigation::goesOnFromAnotherItemShown()
{
    logInAndWaitForTheFirstPage();
    m_navigator->openLibraryMedia(m_library.get(), 0);
    QTRY_COMPARE(m_library->count(), resultCount);
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);
    QSignalSpy positionChanged(m_navigator.get(), &Navigator::positionChanged);

    m_navigator->continueFrom(3);

    QCOMPARE(requested.count(), 0);
    QCOMPARE(positionChanged.count(), 1);
    QCOMPARE(m_navigator->currentIndex(), 2);
    m_navigator->goToNext();
    QCOMPARE(requestedRows(requested), QList<int>{3});
}

// A variant the search does not find, shown from its row, which goes: next leads to what took the row's place.
void TestLibraryNavigation::keepsAnItemThatIsNotInTheList()
{
    logInAndWaitForTheFirstPage();
    loadAllResults();
    m_navigator->openLibraryMedia(m_library.get(), 0);
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);

    m_navigator->continueFrom(99);
    QCOMPARE(m_navigator->currentIndex(), 0);
    m_library->removeMedia({1});

    QCOMPARE(requested.count(), 0);
    QVERIFY(m_navigator->canGoToNext());
    m_navigator->goToNext();
    QCOMPARE(requestedRows(requested), QList<int>{0});
    QCOMPARE(m_library->mediaAt(0)->id, 2);

    m_library->removeMedia({2});  // on screen by a step again: the next one follows as ever
    QCOMPARE(requestedRows(requested), QList<int>({0, 0}));
}

void TestLibraryNavigation::returnsToTheRowFromAnotherItem()
{
    logInAndWaitForTheFirstPage();
    loadAllResults();
    m_navigator->openLibraryMedia(m_library.get(), 1);
    QSignalSpy requested(m_navigator.get(), &Navigator::libraryMediaRequested);
    QSignalSpy nothingLeft(m_navigator.get(), &Navigator::nothingLeftToShow);

    m_navigator->returnToRow();  // it is on screen
    QCOMPARE(requested.count(), 0);
    m_navigator->continueFrom(99);
    m_navigator->returnToRow();
    QCOMPARE(requestedRows(requested), QList<int>{1});

    m_navigator->continueFrom(99);
    m_library->removeMedia({1, 2, 3, 4, 5, 6, 7});
    QCOMPARE(nothingLeft.count(), 0);
    m_navigator->returnToRow();
    QCOMPARE(nothingLeft.count(), 1);
    QCOMPARE(requested.count(), 1);
}

}  // namespace photobook::viewer

QTEST_GUILESS_MAIN(photobook::viewer::TestLibraryNavigation)

#include "TestLibraryNavigation.moc"
