/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <numeric>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMetaProperty>
#include <QSet>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "Connection.hpp"
#include "Library.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"

namespace photobook::library
{

namespace
{

using connection::Connection;
using fakes::FakeServer;
using fakes::imageJson;
using fakes::jsonResponse;
using fakes::mediaPageJson;
using fakes::videoJson;
using server_client::HttpRequest;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString mediaUrl = serverUrl + QStringLiteral("/api/v1/media");

// The ids of the selected media, in the order of the results
QList<int> selectedIds(const Library& library)
{
    QList<int> ids;
    for (const server_client::Media& media : library.selectedMedia())
    {
        ids.append(media.id);
    }

    return ids;
}

// The cursor of the second page of the request's search, e.g. "page2:taken_at:summer".
QString cursorFor(const HttpRequest& request)
{
    return QStringLiteral("page2:%1:%2")
        .arg(fakes::queryValue(request, QStringLiteral("sort")), fakes::queryValue(request, QStringLiteral("q")));
}

}  // namespace

class TestLibrary : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void loadsTheFirstPageOnceLoggedIn();
    void loadsTheNextPageWhenTheGridAsks();
    void searchesAndStartsOver();
    void searchesInsideTheTab();
    void reloadsOnlyForOtherRules();
    void showsATabInOneSearch();
    void showsATabOfAnotherSortOnly();
    void namesTheGroupingsForTheTabs();
    void groupsByTheSortsDate();
    void changesOnlyTheHeadingsForAnotherGrouping();
    void keepsARandomOrderWhilePaging();
    void ignoresTheAnswerToAnOlderSearch();
    void neverMixesANewOrderWithTheOldOrdersPages();
    void showsWhyASearchFailed();
    void emptiesWhenLoggedOut();
    void givesTheGridWhatItShows();
    void marksVideosWithTheirLength();
    void knowsTheTotalOfTheSearch();
    void ignoresTheTotalOfAnOlderSearch();
    void replacesAnItemAfterItChanged();

    void loadsNoAlbumUntilOneIsOpened();
    void opensAnAlbumInItsOwnOrder();
    void saysWhenAnAlbumHasNoMedia();

    void togglesTheSelectionOfAnItem();
    void selectsARange();
    void actsOnTheSelectionElseOnTheTile();
    void deletesOneItem();
    void deletesTheSelectionAtOnce();
    void keepsEverythingWhenTheServerRefuses();
    void deletesOneThingAtATime();
    void removesWhatWasDeletedElsewhere();
    void linksTheSelectionInTheOrderOfTheList();
    void linksNothingWithoutTwo();
    void keepsTheSelectionWhenNothingWasLinked();
    void showsTheNextVariantForADeletedOne();
    void dropsADeletedOneWhoseVariantsCannotBeAsked();
    void showsTheNextVariantForOneDeletedElsewhere();
    void placesTheVariantThatShowsNow();
    void placesAnUnlinkedVariantBesideTheOther();
    void saysThatAllIsLoadedWhenTheLastPageAddsNothing();
    void dropsVariantsTheSearchDoesNotFind();
    void leavesVariantsItDoesNotShow();
    void ignoresVariantsPlacedForAnOlderSearch();
    void removesNeighbouringRowsTogether();
    void removesSeparateRowsFromTheLastOn();
    void movesAnItemWithinAnAlbum();
    void movesTheSelectionInItsOrderToTheEnd();
    void putsTheSelectionAroundTheDraggedItem();
    void sendsNothingWhenDroppedInPlace();
    void movesAnUnselectedItemAlone();
    void movesNoMoreThanTheServerTakes();
    void cancelsAMove();
    void undoesAMoveTheServerRefuses();
    void leavesTheNextAlbumAloneWhenAMoveIsRefused();
    void dropsWhatGoesToTheUnloadedEnd();
    void removesTheChosenFromTheAlbum();
    void countsImagesVideosAndDates();
    void addsARangeToTheSelection();
    void startsARangeAtTheClickedItem();
    void startsARangeAtTheItemWhereverItIsNow();
    void keepsTheSelectionWhilePagesLoad();
    void emptiesTheSelectionForANewSearch();
    void tellsTheTilesWhoseSelectionChanged();
    void startsAndStopsSelecting();
    void startsSelectingWhenAnItemIsSelected();
    void goesOnSelectingAfterANewSearch();
    void stopsSelectingWhenLoggedOut();

private:
    // What the search finds of an item and its variants; the variants shown for an id without an entry: none
    void showForVariantsOf(const QHash<int, int>& shownIds);
    // Image 1 with variants: the server lists them as 1, 31 and 32.
    void giveTheFirstImageVariants();
    QList<HttpRequest> searches() const;
    std::unique_ptr<Library> openedAlbum(const QString& name, int count);
    static QList<int> idsIn(const Library& library);
    QJsonObject lastMoveBody(const QString& album) const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Library> m_library;
    FakeServer::Handler m_mediaSearch;  // the answers to the searches
};

// Logged in from the last run: the kept token is checked at start. All images: two pages (1, 2 and 3). The album
// vacation_2015 holds 5 and 4, in that order; the album trip 11, 12, 13 and 14; the album gone has no images left.
void TestLibrary::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    m_mediaSearch = [](const HttpRequest& request) {
        const QString album = fakes::queryValue(request, QStringLiteral("album"));
        if (album == QLatin1String("trip"))
        {
            return mediaPageJson({11, 12, 13, 14}, QString(), 4);
        }

        if (album == QLatin1String("crowd"))  // one more than the server changes at once
        {
            QList<int> mediaIds(1001);
            std::iota(mediaIds.begin(), mediaIds.end(), 1);
            return mediaPageJson(mediaIds, QString(), 1001);
        }

        if (album == QLatin1String("long_trip"))  // in two pages
        {
            const bool secondPage = !fakes::queryValue(request, QStringLiteral("cursor")).isEmpty();
            return secondPage ? mediaPageJson({23}, QString()) : mediaPageJson({21, 22}, QStringLiteral("more"), 3);
        }

        if (!album.isEmpty())
        {
            const QList<int> imageIds = album == QLatin1String("vacation_2015") ? QList<int>{5, 4} : QList<int>{};
            return mediaPageJson(imageIds, QString(), static_cast<int>(imageIds.size()));
        }

        if (fakes::queryValue(request, QStringLiteral("q")) == QLatin1String("category:photo"))
        {
            return mediaPageJson({7}, QString(), 1);
        }

        if (fakes::queryValue(request, QStringLiteral("q")) == QLatin1String("waves"))
        {
            return jsonResponse(200,
                                {{QStringLiteral("items"), QJsonArray{videoJson(9, 222400), imageJson(8)}},
                                 {QStringLiteral("next_cursor"), QJsonValue(QJsonValue::Null)},
                                 {QStringLiteral("total"), 2}});
        }

        // Like a real cursor, this one belongs to its search: the sort and the text.
        const QString nextPage = cursorFor(request);
        if (fakes::queryValue(request, QStringLiteral("cursor")) == nextPage)
        {
            return mediaPageJson({3}, QString());
        }

        return mediaPageJson({1, 2}, nextPage, 3);
    };
    m_server->answerWith("GET", mediaUrl, m_mediaSearch);

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    m_library = std::make_unique<Library>(m_connection.get());
}

QList<HttpRequest> TestLibrary::searches() const
{
    return m_server->requestsTo("GET", mediaUrl);
}

void TestLibrary::loadsTheFirstPageOnceLoggedIn()
{
    QCOMPARE(m_library->count(), 0);  // not logged in yet

    fakes::logIn(*m_connection);

    QTRY_COMPARE(m_library->count(), 2);
    const HttpRequest request = searches().first();
    QCOMPARE(fakes::queryValue(request, QStringLiteral("limit")), QStringLiteral("100"));
    QCOMPARE(fakes::queryValue(request, QStringLiteral("sort")), QStringLiteral("taken_at"));
    QCOMPARE(fakes::queryValue(request, QStringLiteral("order")), QStringLiteral("desc"));
    QVERIFY(m_library->canFetchMore({}));
    QVERIFY(m_library->hasMoreToLoad());
}

void TestLibrary::loadsTheNextPageWhenTheGridAsks()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);

    m_library->loadMore();

    QTRY_COMPARE(m_library->count(), 3);
    QCOMPARE(fakes::queryValue(searches().last(), QStringLiteral("cursor")), QStringLiteral("page2:taken_at:"));
    QVERIFY(!m_library->canFetchMore({}));
    QVERIFY(!m_library->hasMoreToLoad());
}

void TestLibrary::searchesAndStartsOver()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);

    m_library->search(QStringLiteral("  category:photo "));

    QTRY_COMPARE(m_library->count(), 1);
    QCOMPARE(m_library->searchText(), QStringLiteral("category:photo"));
    QCOMPARE(fakes::queryValue(searches().last(), QStringLiteral("q")), QStringLiteral("category:photo"));
    QCOMPARE(m_library->mediaAt(0)->id, 7);
}

// The tab's query after the user's search, as terms of their own; alone when nothing is typed
void TestLibrary::searchesInsideTheTab()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);

    m_library->showTab(QStringLiteral("category:photo"), {}, m_library->order());

    QTRY_COMPARE(m_library->count(), 1);  // the fake's answer to "category:photo"
    QCOMPARE(fakes::queryValue(searches().last(), QStringLiteral("q")), QStringLiteral("category:photo"));

    m_library->showTab(QStringLiteral("(character:*|hero@sample_studio) -rating:private"), {}, m_library->order());
    m_library->search(QStringLiteral("summer"));

    QTRY_COMPARE(fakes::queryValue(searches().last(), QStringLiteral("q")),
                 QStringLiteral("summer (character:*|hero@sample_studio) -rating:private"));
    QCOMPARE(m_library->searchText(), QStringLiteral("summer"));  // the field shows the user's own text
}

void TestLibrary::reloadsOnlyForOtherRules()
{
    fakes::logIn(*m_connection);
    m_library->showTab(QStringLiteral("-rating:private"), {}, m_library->order());
    QTRY_COMPARE(fakes::queryValue(searches().last(), QStringLiteral("q")), QStringLiteral("-rating:private"));
    const qsizetype asked = searches().size();

    m_library->showTab(QStringLiteral("-rating:private"), {}, m_library->order());
    QTest::qWait(50);

    QCOMPARE(searches().size(), asked);
}

// Its filter, the text searched in it and its sort: the field and the sort box follow.
void TestLibrary::showsATabInOneSearch()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    const qsizetype asked = searches().size();
    QSignalSpy searchChanged(m_library.get(), &Library::searchChanged);

    m_library->showTab(QStringLiteral("-rating:private"), QStringLiteral(" summer "), Library::Order::OldestFirst);
    QTRY_VERIFY(!m_library->isLoading());
    QTest::qWait(20);

    QCOMPARE(searches().size(), asked + 1);
    QCOMPARE(fakes::queryValue(searches().last(), QStringLiteral("q")), QStringLiteral("summer -rating:private"));
    QCOMPARE(fakes::queryValue(searches().last(), QStringLiteral("order")), QStringLiteral("asc"));
    QCOMPARE(m_library->searchText(), QStringLiteral("summer"));
    QCOMPARE(m_library->order(), Library::Order::OldestFirst);
    QCOMPARE(searchChanged.size(), 1);
}

// E.g. a tab with the same filter and no search
void TestLibrary::showsATabOfAnotherSortOnly()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    const qsizetype asked = searches().size();

    m_library->showTab({}, {}, Library::Order::OldestFirst);
    QTRY_VERIFY(!m_library->isLoading());

    QCOMPARE(searches().size(), asked + 1);
    QCOMPARE(fakes::queryValue(searches().last(), QStringLiteral("order")), QStringLiteral("asc"));
    QCOMPARE(m_library->order(), Library::Order::OldestFirst);
}

void TestLibrary::namesTheGroupingsForTheTabs()
{
    for (const Library::Grouping grouping :
         {Library::Grouping::None, Library::Grouping::Year, Library::Grouping::Month})
    {
        QCOMPARE(Library::groupingFromWord(Library::wordOf(grouping)), grouping);
    }

    QCOMPARE(Library::wordOf(Library::Grouping::Month), QStringLiteral("month"));
    QCOMPARE(Library::wordOf(Library::Grouping::None), QString());
    QCOMPARE(Library::groupingFromWord(QStringLiteral("category")), Library::Grouping::None);  // an album tab's
}

// The fake's photos were taken on 2025-07-14 and came into the library on 2026-11-15 (UTC, the evening).
void TestLibrary::groupsByTheSortsDate()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    const auto groupOfFirst = [this]() { return m_library->index(0).data(Library::GroupRole).toString(); };
    const QString ungrouped = groupOfFirst();

    m_library->setGrouping(Library::Grouping::Year);
    const QString takenYear = groupOfFirst();
    m_library->setGrouping(Library::Grouping::Month);
    const QString takenMonth = groupOfFirst();
    m_library->setOrder(Library::Order::RecentlyAdded);
    QTRY_COMPARE(m_library->count(), 2);
    const QString addedMonth = groupOfFirst();
    m_library->setOrder(Library::Order::Random);
    QTRY_COMPARE(m_library->count(), 2);

    QCOMPARE(ungrouped, QString());
    QCOMPARE(takenYear, QStringLiteral("2025"));
    QCOMPARE(takenMonth, QLocale().standaloneMonthName(7) + QStringLiteral(" 2025"));
    QCOMPARE(addedMonth, QLocale().standaloneMonthName(11) + QStringLiteral(" 2026"));
    QCOMPARE(groupOfFirst(), QString());  // no groups in a random order
    QCOMPARE(m_library->roleNames().value(Library::GroupRole), QByteArray("group"));
}

// No new search
void TestLibrary::changesOnlyTheHeadingsForAnotherGrouping()
{
    QSignalSpy changedWhileEmpty(m_library.get(), &Library::dataChanged);
    m_library->setGrouping(Library::Grouping::Month);  // nothing to change yet
    QCOMPARE(changedWhileEmpty.size(), 0);
    m_library->setGrouping(Library::Grouping::None);
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    const qsizetype asked = searches().size();
    QSignalSpy dataChanged(m_library.get(), &Library::dataChanged);
    QSignalSpy groupingChanged(m_library.get(), &Library::groupingChanged);

    m_library->setGrouping(Library::Grouping::Year);
    m_library->setGrouping(Library::Grouping::Year);
    QTest::qWait(20);

    QCOMPARE(groupingChanged.size(), 1);
    QCOMPARE(dataChanged.size(), 1);
    QCOMPARE(dataChanged.at(0).at(0).toModelIndex(), m_library->index(0));
    QCOMPARE(dataChanged.at(0).at(1).toModelIndex(), m_library->index(1));
    QCOMPARE(dataChanged.at(0).at(2).value<QList<int>>(), QList<int>({Library::GroupRole}));
    QCOMPARE(searches().size(), asked);
    QCOMPARE(m_library->grouping(), Library::Grouping::Year);
}

void TestLibrary::keepsARandomOrderWhilePaging()
{
    fakes::logIn(*m_connection);

    m_library->setOrder(Library::Order::Random);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->fetchMore({});
    QTRY_COMPARE(m_library->count(), 3);

    const QList<HttpRequest> randomSearches = searches().mid(searches().size() - 2);
    QCOMPARE(fakes::queryValue(randomSearches.first(), QStringLiteral("sort")), QStringLiteral("random"));
    const QString seed = fakes::queryValue(randomSearches.first(), QStringLiteral("seed"));
    QVERIFY(!seed.isEmpty());
    QCOMPARE(fakes::queryValue(randomSearches.last(), QStringLiteral("seed")), seed);  // the second page fits the first
}

void TestLibrary::ignoresTheAnswerToAnOlderSearch()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_server->holdAnswers = true;

    m_library->search(QStringLiteral("summer"));          // all images: 1 and 2
    m_library->search(QStringLiteral("category:photo"));  // image 7
    m_server->releaseAnswer(1);                           // the newer search's page is answered first…
    m_server->releaseAnswers();                           // …and the older one after it

    QTRY_COMPARE(m_library->count(), 1);
    QTest::qWait(50);  // give the older answer time to arrive, if it were not ignored
    QCOMPARE(m_library->count(), 1);
    QCOMPARE(m_library->mediaAt(0)->id, 7);
}

// The grid asks for more whenever it changes: when the list is emptied for the new search, when the change
// is announced, as images arrive, as the busy indicator goes. The old search's next page must never be asked
// for in the new one, which the server refuses, and no page twice.
void TestLibrary::neverMixesANewOrderWithTheOldOrdersPages()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);  // a next page is waiting
    const auto askForMore = [this]() { m_library->loadMore(); };
    connect(m_library.get(), &Library::modelReset, this, askForMore);
    connect(m_library.get(), &Library::countChanged, this, askForMore);
    connect(m_library.get(), &Library::searchChanged, this, askForMore);
    connect(m_library.get(), &Library::loadingChanged, this, askForMore);

    m_library->setOrder(Library::Order::Random);
    m_library->search(QStringLiteral("summer"));

    QSet<QUrl> asked;
    for (const HttpRequest& request : searches())  // every next page belongs to the search it is asked for in
    {
        const QString cursor = fakes::queryValue(request, QStringLiteral("cursor"));
        QVERIFY2(cursor.isEmpty() || cursor == cursorFor(request), qPrintable(request.url.toString()));
        if (fakes::queryValue(request, QStringLiteral("sort")) != QLatin1String("random"))  // a new seed each time
        {
            QVERIFY2(!asked.contains(request.url), qPrintable(request.url.toString()));
            asked.insert(request.url);
        }
    }

    QCOMPARE(m_library->count(), 3);  // both pages of the last search, once
}

void TestLibrary::showsWhyASearchFailed()
{
    m_server->answerWith("GET", mediaUrl, [](const HttpRequest&) {
        return jsonResponse(400,
                            {{QStringLiteral("type"), QStringLiteral("t")},
                             {QStringLiteral("title"), QStringLiteral("Invalid search")},
                             {QStringLiteral("status"), 400},
                             {QStringLiteral("code"), QStringLiteral("invalid_query")},
                             {QStringLiteral("detail"), QStringLiteral("There is no namespace weather.")}});
    });

    fakes::logIn(*m_connection);

    QTRY_COMPARE(m_library->errorMessage(), QStringLiteral("Invalid search. There is no namespace weather."));
    QVERIFY(!m_library->canFetchMore({}));  // no endless retries; a new search tries again
}

void TestLibrary::emptiesWhenLoggedOut()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);

    m_connection->logOut();

    QCOMPARE(m_library->count(), 0);
    QVERIFY(!m_library->canFetchMore({}));
}

void TestLibrary::givesTheGridWhatItShows()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);

    const QModelIndex first = m_library->index(0);

    QCOMPARE(m_library->mediaAt(first.row())->id, 1);
    QCOMPARE(m_library->data(first, Library::FileNameRole).toString(), QStringLiteral("photo_1.jpg"));
    QCOMPARE(m_library->data(first, Library::ThumbnailUrlRole).toUrl(),
             QUrl(serverUrl + QStringLiteral("/api/v1/media/1/thumbnail?size=256")));
    QCOMPARE(m_library->data(first, Library::LargeThumbnailUrlRole).toUrl(),
             QUrl(serverUrl + QStringLiteral("/api/v1/media/1/thumbnail?size=1024")));
    QCOMPARE(m_library->data(first, Library::TakenAtRole).toDateTime().date(), QDate(2025, 7, 14));
    QCOMPARE(m_library->roleNames().value(Library::ThumbnailUrlRole), QByteArray("thumbnailUrl"));

    QCOMPARE(m_library->mediaAt(1)->id, 2);  // all of an image, for the viewer
    QCOMPARE(m_library->mediaAt(2), std::nullopt);
    QCOMPARE(m_library->mediaAt(-1), std::nullopt);
}

void TestLibrary::marksVideosWithTheirLength()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);

    m_library->search(QStringLiteral("waves"));

    QTRY_COMPARE(m_library->mediaAt(0)->id, 9);
    QVERIFY(m_library->data(m_library->index(0), Library::IsVideoRole).toBool());
    QCOMPARE(m_library->data(m_library->index(0), Library::DurationTextRole).toString(), QStringLiteral("3:42"));
    QVERIFY(!m_library->data(m_library->index(1), Library::IsVideoRole).toBool());
    QCOMPARE(m_library->data(m_library->index(1), Library::DurationTextRole).toString(), QString());
    QCOMPARE(m_library->roleNames().value(Library::DurationTextRole), QByteArray("durationText"));
}

void TestLibrary::knowsTheTotalOfTheSearch()
{
    QCOMPARE(m_library->totalCount(), -1);  // not logged in yet
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->totalCount(), 3);
    QCOMPARE(m_library->count(), 2);  // more than the first page holds

    QSignalSpy totalCountChanged(m_library.get(), &Library::totalCountChanged);
    m_library->search(QStringLiteral("category:photo"));

    QTRY_COMPARE(m_library->totalCount(), 1);
    QCOMPARE(totalCountChanged.count(), 2);  // unknown while the new search runs, then its total
}

void TestLibrary::ignoresTheTotalOfAnOlderSearch()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->totalCount(), 3);
    m_server->holdAnswers = true;

    m_library->search(QStringLiteral("summer"));          // a total of 3
    m_library->search(QStringLiteral("category:photo"));  // a total of 1
    m_server->releaseAnswer(1);                           // the newer search's page arrives first…
    m_server->releaseAnswers();                           // …and the older one after it

    QTRY_COMPARE(m_library->totalCount(), 1);
    QTest::qWait(50);
    QCOMPARE(m_library->totalCount(), 1);
}

void TestLibrary::replacesAnItemAfterItChanged()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    QSignalSpy dataChanged(m_library.get(), &Library::dataChanged);
    server_client::Media retagged = *m_library->mediaAt(1);
    retagged.tags = {QStringLiteral("general:sunset")};

    m_library->replaceMedia(retagged);

    QCOMPARE(m_library->mediaAt(1)->tags, QStringList{QStringLiteral("general:sunset")});
    QCOMPARE(dataChanged.count(), 1);
    QCOMPARE(dataChanged.first().first().toModelIndex().row(), 1);

    server_client::Media notShown = retagged;
    notShown.id = 99;
    m_library->replaceMedia(notShown);
    QCOMPARE(dataChanged.count(), 1);  // not in the results: nothing changes
}

// Ctrl+click
void TestLibrary::togglesTheSelectionOfAnItem()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    QSignalSpy selectionChanged(m_library.get(), &Library::selectionChanged);

    m_library->toggleSelected(1);
    QCOMPARE(selectedIds(*m_library), QList<int>{2});
    QVERIFY(m_library->data(m_library->index(1), Library::SelectedRole).toBool());

    m_library->toggleSelected(1);
    QVERIFY(m_library->selectedMedia().isEmpty());
    QCOMPARE(selectionChanged.count(), 2);
}

// Shift+click: from where the range started, instead of the selection so far
void TestLibrary::selectsARange()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->loadMore();
    QTRY_COMPARE(m_library->count(), 3);

    m_library->toggleSelected(2);
    m_library->selectRange(0, false);

    QCOMPARE(selectedIds(*m_library), QList<int>({1, 2, 3}));  // in the order of the results
    QCOMPARE(m_library->selectedMedia().last().originalFilename, QStringLiteral("photo_3.jpg"));

    m_library->selectRange(1, false);
    QCOMPARE(selectedIds(*m_library), QList<int>({2, 3}));  // the range still starts at the third
}

// The waves search has video 9, then image 8.
void TestLibrary::actsOnTheSelectionElseOnTheTile()
{
    fakes::logIn(*m_connection);
    m_library->search(QStringLiteral("waves"));
    QTRY_COMPARE(m_library->count(), 2);

    QCOMPARE(m_library->chosenMedia(1).size(), 1);
    QCOMPARE(m_library->chosenMedia(1).first().id, 8);
    QCOMPARE(m_library->chosenVideoCount(1), 0);
    QCOMPARE(m_library->chosenVideoCount(0), 1);
    QVERIFY(m_library->chosenMedia(5).isEmpty());

    m_library->toggleSelected(0);
    m_library->toggleSelected(1);

    QCOMPARE(m_library->chosenMedia(1).size(), 2);  // also when the clicked tile is one of them
    QCOMPARE(m_library->chosenVideoCount(1), 1);
    m_library->toggleSelected(0);
    QCOMPARE(m_library->chosenVideoCount(0), 0);  // the clicked video is not selected
}

// The first page has images 1 and 2 of 3.
void TestLibrary::deletesOneItem()
{
    m_server->answer(
        "POST", mediaUrl + QStringLiteral("/bulk-delete"), jsonResponse(200, {{QStringLiteral("deleted"), 1}}));
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    QSignalSpy deleted(m_library.get(), &Library::mediaDeleted);
    m_server->holdAnswers = true;

    m_library->deleteItem(*m_library->mediaAt(1));

    QVERIFY(m_library->isDeleting());
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl + QStringLiteral("/bulk-delete")).size(), 1);
    const HttpRequest request = m_server->requestsTo("POST", mediaUrl + QStringLiteral("/bulk-delete")).first();
    QCOMPARE(QJsonDocument::fromJson(request.body).object().value(QStringLiteral("media_ids")).toArray(),
             QJsonArray({2}));
    m_server->releaseAnswers();
    QTRY_COMPARE(deleted.size(), 1);
    QVERIFY(!m_library->isDeleting());
    QCOMPARE(deleted.first().first().value<QList<int>>(), QList<int>{2});
    QCOMPARE(m_library->count(), 1);
    QCOMPARE(m_library->mediaAt(0)->id, 1);
    QCOMPARE(m_library->totalCount(), 2);
}

void TestLibrary::deletesTheSelectionAtOnce()
{
    m_server->answer(
        "POST", mediaUrl + QStringLiteral("/bulk-delete"), jsonResponse(200, {{QStringLiteral("deleted"), 2}}));
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->toggleSelected(0);
    m_library->toggleSelected(1);
    QCOMPARE(m_library->chosenCount(1), 2);
    QSignalSpy selectionChanged(m_library.get(), &Library::selectionChanged);

    m_library->deleteChosenMedia(1);

    QTRY_COMPARE(m_library->count(), 0);
    const HttpRequest request = m_server->requestsTo("POST", mediaUrl + QStringLiteral("/bulk-delete")).first();
    QCOMPARE(QJsonDocument::fromJson(request.body).object().value(QStringLiteral("media_ids")).toArray(),
             QJsonArray({1, 2}));
    QVERIFY(m_library->selectedMedia().isEmpty());
    QCOMPARE(selectionChanged.size(), 1);
}

void TestLibrary::keepsEverythingWhenTheServerRefuses()
{
    m_server->answer("POST", mediaUrl + QStringLiteral("/bulk-delete"), fakes::problem(403, "delete_not_allowed"));
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    QSignalSpy failed(m_library.get(), &Library::deleteFailed);
    QSignalSpy deleted(m_library.get(), &Library::mediaDeleted);

    m_library->deleteItem(*m_library->mediaAt(0));

    QTRY_COMPARE(failed.size(), 1);
    QVERIFY(failed.first().first().toString().startsWith(QStringLiteral("Nothing was deleted: ")));
    QCOMPARE(deleted.size(), 0);
    QCOMPARE(m_library->count(), 2);
    QVERIFY(!m_library->isDeleting());
}

void TestLibrary::deletesOneThingAtATime()
{
    m_server->answer(
        "POST", mediaUrl + QStringLiteral("/bulk-delete"), jsonResponse(200, {{QStringLiteral("deleted"), 1}}));
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_server->holdAnswers = true;

    m_library->deleteItem(*m_library->mediaAt(0));
    m_library->deleteItem(*m_library->mediaAt(1));  // a second Delete meanwhile

    QCOMPARE(m_server->requestsTo("POST", mediaUrl + QStringLiteral("/bulk-delete")).size(), 1);
    m_server->releaseAnswers();
    QTRY_COMPARE(m_library->count(), 1);
}

// E.g. from the album view's list: no request, only the rows
void TestLibrary::removesWhatWasDeletedElsewhere()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    const qsizetype requests = m_server->requests.size();

    m_library->removeMedia({1, 99});

    QCOMPARE(m_library->count(), 1);
    QCOMPARE(m_library->mediaAt(0)->id, 2);
    QCOMPARE(m_server->requests.size(), requests);
}

// One by one, a large selection in a long list would freeze the app for seconds.
void TestLibrary::showForVariantsOf(const QHash<int, int>& shownIds)
{
    const FakeServer::Handler otherSearches = m_mediaSearch;
    m_server->answerWith("GET", mediaUrl, [shownIds, otherSearches](const HttpRequest& request) {
        const QString variantsOf = fakes::queryValue(request, QStringLiteral("variants_of"));
        if (variantsOf.isEmpty())
        {
            return otherSearches(request);
        }

        const int asked = variantsOf.toInt();
        return mediaPageJson(shownIds.contains(asked) ? QList<int>{shownIds.value(asked)} : QList<int>{}, {}, 1);
    });
}

void TestLibrary::linksTheSelectionInTheOrderOfTheList()
{
    const QString url = mediaUrl + QStringLiteral("/variants");
    m_server->answer(
        "POST",
        url,
        jsonResponse(200, {{QStringLiteral("items"), QJsonArray{imageJson(1), imageJson(2), imageJson(8)}}}));
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->toggleSelected(1);
    m_library->toggleSelected(0);
    QSignalSpy regrouped(m_library.get(), &Library::regrouped);
    m_server->holdAnswers = true;

    m_library->linkSelected();
    QVERIFY(m_library->isLinking());
    m_library->linkSelected();  // a second time meanwhile
    m_server->releaseAnswers();

    QTRY_COMPARE(regrouped.size(), 1);
    QVERIFY(!m_library->isLinking());
    QCOMPARE(m_server->requestsTo("POST", url).size(), 1);
    QCOMPARE(QJsonDocument::fromJson(m_server->requestsTo("POST", url).first().body)
                 .object()
                 .value(QStringLiteral("media_ids"))
                 .toArray(),
             QJsonArray({1, 2}));
    QCOMPARE(regrouped.first().at(0).value<QList<int>>(), QList<int>({1, 2, 8}));  // 8 was a variant already
    QCOMPARE(regrouped.first().at(1).value<QList<int>>(), QList<int>{1});
    QCOMPARE(m_library->selectedCount(), 0);
    QVERIFY(m_library->isSelecting());
}

void TestLibrary::linksNothingWithoutTwo()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    const qsizetype requests = m_server->requests.size();

    m_library->linkSelected();
    m_library->toggleSelected(0);
    m_library->linkSelected();

    QCOMPARE(m_server->requests.size(), requests);
}

void TestLibrary::keepsTheSelectionWhenNothingWasLinked()
{
    m_server->answer("POST", mediaUrl + QStringLiteral("/variants"), fakes::problem(404, "not_found"));
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->toggleSelected(0);
    m_library->toggleSelected(1);
    QSignalSpy failed(m_library.get(), &Library::linkFailed);
    QSignalSpy regrouped(m_library.get(), &Library::regrouped);

    m_library->linkSelected();

    QTRY_COMPARE(failed.size(), 1);
    QVERIFY(failed.first().first().toString().startsWith(QStringLiteral("Nothing was linked: ")));
    QCOMPARE(regrouped.size(), 0);
    QCOMPARE(m_library->selectedCount(), 2);
    QVERIFY(!m_library->isLinking());
}

void TestLibrary::giveTheFirstImageVariants()
{
    const FakeServer::Handler otherSearches = m_mediaSearch;
    m_mediaSearch = [otherSearches](const HttpRequest& request) {
        server_client::HttpResponse answer = otherSearches(request);
        QJsonObject page = QJsonDocument::fromJson(answer.body).object();
        QJsonArray items = page.value(QStringLiteral("items")).toArray();
        QJsonObject first = items.first().toObject();
        if (first.value(QStringLiteral("id")).toInt() == 1)
        {
            first.insert(QStringLiteral("variant_count"), 3);
            items.replace(0, first);
            page.insert(QStringLiteral("items"), items);
        }

        return jsonResponse(200, page);
    };
    m_server->answerWith("GET", mediaUrl, m_mediaSearch);
    m_server->answer(
        "GET",
        mediaUrl + QStringLiteral("/1/variants"),
        jsonResponse(200, {{QStringLiteral("items"), QJsonArray{imageJson(1), imageJson(31), imageJson(32)}}}));
    m_server->answer(
        "POST", mediaUrl + QStringLiteral("/bulk-delete"), jsonResponse(200, {{QStringLiteral("deleted"), 2}}));
}

// The other deleted one just goes.
void TestLibrary::showsTheNextVariantForADeletedOne()
{
    giveTheFirstImageVariants();
    showForVariantsOf({{31, 32}});  // the search does not find 31
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    QCOMPARE(m_library->index(0).data(Library::VariantCountRole).toInt(), 3);
    QCOMPARE(m_library->index(1).data(Library::VariantCountRole).toInt(), 0);
    QCOMPARE(m_library->roleNames().value(Library::VariantCountRole), QByteArray("variantCount"));
    m_library->toggleSelected(0);
    m_library->toggleSelected(1);
    QSignalSpy deleted(m_library.get(), &Library::mediaDeleted);
    QList<int> idsWhenDeleted;
    connect(m_library.get(), &Library::mediaDeleted, this, [&]() { idsWhenDeleted = idsIn(*m_library); });

    m_library->deleteChosenMedia(0);

    QTRY_COMPARE(deleted.size(), 1);
    QCOMPARE(idsWhenDeleted, QList<int>{32});  // done by then, for the viewer
    QCOMPARE(m_library->totalCount(), 2);
    QCOMPARE(m_library->selectedCount(), 0);
    QVERIFY(!m_library->isDeleting());
    QCOMPARE(deleted.first().at(0).value<QList<int>>(), QList<int>({1, 2}));
    QCOMPARE(deleted.first().at(1).value<QList<QList<int>>>(), QList<QList<int>>({{1, 31, 32}}));
}

void TestLibrary::dropsADeletedOneWhoseVariantsCannotBeAsked()
{
    giveTheFirstImageVariants();
    const FakeServer::Handler search = m_mediaSearch;
    m_server->answerWith("GET", mediaUrl, [search](const HttpRequest& request) {
        return fakes::queryValue(request, QStringLiteral("variants_of")).isEmpty() ? search(request)
                                                                                   : fakes::problem(500, "internal");
    });
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);

    m_library->deleteChosenMedia(0);

    QTRY_COMPARE(idsIn(*m_library), QList<int>{2});
    QVERIFY(!m_library->isDeleting());
}

void TestLibrary::showsTheNextVariantForOneDeletedElsewhere()
{
    showForVariantsOf({{31, 31}, {32, 32}});
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);

    m_library->takeDeleted({1, 2}, {{2, 32}, {1, 31}});

    QTRY_COMPARE(idsIn(*m_library), QList<int>({31, 32}));  // each in its own place
    m_library->takeDeleted({31}, {});
    QCOMPARE(idsIn(*m_library), QList<int>{32});
}

// E.g. another one was put first. The list has 1 and 2 of 3 items.
void TestLibrary::placesTheVariantThatShowsNow()
{
    showForVariantsOf({{1, 31}});
    m_library->showTab(QStringLiteral("rating:public"), QStringLiteral("summer"), Library::Order::Random);
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->toggleSelected(0);
    QSignalSpy placed(m_library.get(), &Library::variantsPlaced);
    QSignalSpy selectionChanged(m_library.get(), &Library::selectionChanged);
    QSignalSpy removed(m_library.get(), &Library::rowsRemoved);

    m_library->placeVariants({1, 31, 32}, {1});

    QTRY_COMPARE(placed.size(), 1);
    QCOMPARE(idsIn(*m_library), QList<int>({31, 2}));
    QCOMPARE(removed.size(), 0);  // the viewer keeps its place
    QCOMPARE(m_library->totalCount(), 3);
    QVERIFY(m_library->selectedMedia().isEmpty());
    QCOMPARE(selectionChanged.size(), 1);
    // The same search as the list's
    const HttpRequest first = searches().first();
    const HttpRequest asked = searches().last();
    QCOMPARE(fakes::queryValue(asked, QStringLiteral("variants_of")), QStringLiteral("1"));
    for (const QString& name : {QStringLiteral("q"), QStringLiteral("sort"), QStringLiteral("seed")})
    {
        QCOMPARE(fakes::queryValue(asked, name), fakes::queryValue(first, name));
    }
}

// The page it belongs on may load later: it is not shown twice.
void TestLibrary::placesAnUnlinkedVariantBesideTheOther()
{
    showForVariantsOf({{3, 3}, {1, 1}});
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->toggleSelected(0);
    QSignalSpy placed(m_library.get(), &Library::variantsPlaced);

    m_library->placeVariants({1, 3}, {3, 1});

    QTRY_COMPARE(placed.size(), 1);
    QCOMPARE(idsIn(*m_library), QList<int>({1, 3, 2}));  // the one that was there keeps its place
    QCOMPARE(selectedIds(*m_library), QList<int>{1});
    QCOMPARE(m_library->totalCount(), 4);

    m_library->loadMore();
    QTRY_VERIFY(!m_library->hasMoreToLoad());
    QCOMPARE(idsIn(*m_library), QList<int>({1, 3, 2}));
}

// The last page holds only what stands beside its variant already.
void TestLibrary::saysThatAllIsLoadedWhenTheLastPageAddsNothing()
{
    showForVariantsOf({{3, 3}, {1, 1}});
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->placeVariants({1, 3}, {3, 1});
    QTRY_COMPARE(m_library->count(), 3);
    const QMetaObject* library = m_library->metaObject();
    // The signal that the pages of the app follow
    QSignalSpy changed(m_library.get(), library->property(library->indexOfProperty("allLoaded")).notifySignal());

    m_library->loadMore();

    QTRY_VERIFY(m_library->allLoaded());
    QCOMPARE(m_library->count(), 3);
    QCOMPARE(changed.size(), 1);
}

void TestLibrary::dropsVariantsTheSearchDoesNotFind()
{
    showForVariantsOf({});
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    QSignalSpy placed(m_library.get(), &Library::variantsPlaced);

    m_library->placeVariants({1, 31}, {31});

    QTRY_COMPARE(placed.size(), 1);
    QCOMPARE(idsIn(*m_library), QList<int>{2});
    QCOMPARE(m_library->totalCount(), 2);
}

void TestLibrary::leavesVariantsItDoesNotShow()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    const qsizetype requests = m_server->requests.size();

    m_library->placeVariants({31, 32}, {31});

    QCOMPARE(m_server->requests.size(), requests);
}

void TestLibrary::ignoresVariantsPlacedForAnOlderSearch()
{
    showForVariantsOf({{1, 31}});
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    QSignalSpy placed(m_library.get(), &Library::variantsPlaced);
    m_server->holdAnswers = true;
    m_library->placeVariants({1, 31}, {1});

    m_library->search(QStringLiteral("summer"));
    m_server->releaseAnswer(1);
    QTRY_COMPARE(m_library->count(), 2);
    m_server->releaseAnswers();
    QCoreApplication::processEvents();

    QCOMPARE(placed.size(), 0);
    QCOMPARE(idsIn(*m_library), QList<int>({1, 2}));
}

void TestLibrary::removesNeighbouringRowsTogether()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->loadMore();
    QTRY_COMPARE(m_library->count(), 3);
    QSignalSpy removed(m_library.get(), &Library::rowsRemoved);

    m_library->removeMedia({2, 1});

    QCOMPARE(m_library->count(), 1);
    QCOMPARE(m_library->mediaAt(0)->id, 3);
    QCOMPARE(removed.size(), 1);
    QCOMPARE(removed.first().at(1).toInt(), 0);
    QCOMPARE(removed.first().at(2).toInt(), 1);
}

void TestLibrary::removesSeparateRowsFromTheLastOn()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->loadMore();
    QTRY_COMPARE(m_library->count(), 3);
    QSignalSpy removed(m_library.get(), &Library::rowsRemoved);

    m_library->removeMedia({1, 3});

    QCOMPARE(m_library->count(), 1);
    QCOMPARE(m_library->mediaAt(0)->id, 2);
    QCOMPARE(removed.size(), 2);
    QCOMPARE(removed.first().at(1).toInt(), 2);
}

// Ctrl+Shift+click
void TestLibrary::addsARangeToTheSelection()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->loadMore();
    QTRY_COMPARE(m_library->count(), 3);
    m_library->toggleSelected(0);
    m_library->toggleSelected(2);

    m_library->selectRange(1, true);

    QCOMPARE(selectedIds(*m_library), QList<int>({1, 2, 3}));
}

void TestLibrary::startsARangeAtTheClickedItem()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);

    m_library->selectRange(1, false);  // no range started yet

    QCOMPARE(selectedIds(*m_library), QList<int>{2});
}

// An unlinked variant came to stand before it.
void TestLibrary::startsARangeAtTheItemWhereverItIsNow()
{
    showForVariantsOf({{3, 3}, {1, 1}});
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->toggleSelected(1);
    m_library->placeVariants({1, 3}, {3, 1});
    QTRY_COMPARE(idsIn(*m_library), QList<int>({1, 3, 2}));

    m_library->selectRange(1, false);

    QCOMPARE(selectedIds(*m_library), QList<int>({3, 2}));
}

void TestLibrary::keepsTheSelectionWhilePagesLoad()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->toggleSelected(0);

    m_library->loadMore();
    QTRY_COMPARE(m_library->count(), 3);
    server_client::Media retagged = *m_library->mediaAt(0);
    retagged.tags = {QStringLiteral("general:sunset")};
    m_library->replaceMedia(retagged);

    QCOMPARE(selectedIds(*m_library), QList<int>{1});
}

void TestLibrary::emptiesTheSelectionForANewSearch()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->toggleSelected(0);
    QSignalSpy selectionChanged(m_library.get(), &Library::selectionChanged);

    m_library->search(QStringLiteral("category:photo"));

    QVERIFY(m_library->selectedMedia().isEmpty());
    QCOMPARE(selectionChanged.count(), 1);
}

void TestLibrary::tellsTheTilesWhoseSelectionChanged()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->loadMore();
    QTRY_COMPARE(m_library->count(), 3);
    m_library->toggleSelected(0);
    QSignalSpy dataChanged(m_library.get(), &Library::dataChanged);

    m_library->selectRange(2, false);  // the first stays, the second and third are new

    QCOMPARE(dataChanged.count(), 1);
    QCOMPARE(dataChanged.first().at(0).toModelIndex().row(), 1);
    QCOMPARE(dataChanged.first().at(1).toModelIndex().row(), 2);
    QCOMPARE(dataChanged.first().at(2).value<QList<int>>(), QList<int>{Library::SelectedRole});
}

// The sidebar's Edit Tags, then Done: the selection goes with it.
void TestLibrary::startsAndStopsSelecting()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    QSignalSpy selectingChanged(m_library.get(), &Library::selectingChanged);

    m_library->startSelecting();
    QVERIFY(m_library->isSelecting());
    m_library->toggleSelected(0);

    m_library->stopSelecting();

    QVERIFY(!m_library->isSelecting());
    QVERIFY(m_library->selectedMedia().isEmpty());
    QCOMPARE(selectingChanged.count(), 2);
}

// Ctrl+click or Shift+click outside the mode: there is no selection without it.
void TestLibrary::startsSelectingWhenAnItemIsSelected()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);

    m_library->toggleSelected(0);
    QVERIFY(m_library->isSelecting());

    m_library->stopSelecting();
    m_library->selectRange(1, false);

    QVERIFY(m_library->isSelecting());
    QCOMPARE(selectedIds(*m_library), QList<int>{2});
}

void TestLibrary::goesOnSelectingAfterANewSearch()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->toggleSelected(0);

    m_library->search(QStringLiteral("category:photo"));

    QVERIFY(m_library->isSelecting());
    QVERIFY(m_library->selectedMedia().isEmpty());
}

void TestLibrary::stopsSelectingWhenLoggedOut()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_library->count(), 2);
    m_library->toggleSelected(0);

    m_connection->logOut();

    QVERIFY(!m_library->isSelecting());
    QVERIFY(m_library->selectedMedia().isEmpty());
}

void TestLibrary::loadsNoAlbumUntilOneIsOpened()
{
    m_library.reset();
    const Library album(m_connection.get(), Library::Content::Album);

    fakes::logIn(*m_connection);

    QTest::qWait(50);
    QVERIFY(searches().isEmpty());
    QCOMPARE(album.count(), 0);
    QVERIFY(!album.canFetchMore({}));
}

void TestLibrary::opensAnAlbumInItsOwnOrder()
{
    m_library.reset();
    Library album(m_connection.get(), Library::Content::Album);
    fakes::logIn(*m_connection);

    album.openAlbum(QStringLiteral("vacation_2015"));

    QTRY_COMPARE(album.count(), 2);
    QCOMPARE(album.mediaAt(0)->id, 5);
    QCOMPARE(album.mediaAt(1)->id, 4);
    QCOMPARE(album.albumName(), QStringLiteral("vacation_2015"));
    QVERIFY(album.errorMessage().isEmpty());
    const HttpRequest request = searches().first();
    QCOMPARE(fakes::queryValue(request, QStringLiteral("album")), QStringLiteral("vacation_2015"));
    QCOMPARE(fakes::queryValue(request, QStringLiteral("sort")), QStringLiteral("album"));
    QVERIFY(fakes::queryValue(request, QStringLiteral("q")).isEmpty());
}

std::unique_ptr<Library> TestLibrary::openedAlbum(const QString& name, int count)
{
    m_library.reset();
    auto album = std::make_unique<Library>(m_connection.get(), Library::Content::Album);
    fakes::logIn(*m_connection);
    album->openAlbum(name);
    if (!QTest::qWaitFor([&album, count]() { return album->count() == count; }))
    {
        qWarning("The album did not load");
    }

    return album;
}

QList<int> TestLibrary::idsIn(const Library& library)
{
    QList<int> ids;
    for (int row = 0; row < library.count(); ++row)
    {
        ids.append(library.mediaAt(row)->id);
    }

    return ids;
}

QJsonObject TestLibrary::lastMoveBody(const QString& album) const
{
    const QList<HttpRequest> moves =
        m_server->requestsTo("POST", serverUrl + QStringLiteral("/api/v1/albums/%1/order").arg(album));
    return moves.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(moves.last().body).object();
}

// Moved in the list while dragged; the server hears of it once dropped.
void TestLibrary::movesAnItemWithinAnAlbum()
{
    m_server->answer("POST", serverUrl + QStringLiteral("/api/v1/albums/trip/order"), fakes::response(204, {}));
    const auto album = openedAlbum(QStringLiteral("trip"), 4);
    QSignalSpy moved(album.get(), &Library::rowsMoved);
    m_server->holdAnswers = true;

    QVERIFY(album->startMove(3));
    QCOMPARE(album->movingMediaId(), 14);
    QCOMPARE(album->movingCount(), 1);
    album->previewMove(2);
    album->previewMove(1);

    QCOMPARE(idsIn(*album), QList<int>({11, 14, 12, 13}));
    QCOMPARE(moved.size(), 2);
    QVERIFY(m_server->requestsTo("POST", serverUrl + QStringLiteral("/api/v1/albums/trip/order")).isEmpty());

    album->finishMove();

    QCOMPARE(album->movingMediaId(), -1);
    QVERIFY(album->isChangingAlbum());
    QVERIFY(!album->startMove(0));  // not while the server is busy
    QTRY_COMPARE(lastMoveBody(QStringLiteral("trip")).value(QStringLiteral("media_ids")).toArray(), QJsonArray({14}));
    QCOMPARE(lastMoveBody(QStringLiteral("trip")).value(QStringLiteral("before_media_id")).toInt(), 12);
    m_server->releaseAnswers();
    QTRY_VERIFY(!album->isChangingAlbum());
    QCOMPARE(idsIn(*album), QList<int>({11, 14, 12, 13}));
}

// While dragged, the others leave the list; the dragged item stands for them all.
void TestLibrary::movesTheSelectionInItsOrderToTheEnd()
{
    m_server->answer("POST", serverUrl + QStringLiteral("/api/v1/albums/trip/order"), fakes::response(204, {}));
    const auto album = openedAlbum(QStringLiteral("trip"), 4);
    album->toggleSelected(0);
    album->toggleSelected(2);

    QVERIFY(album->startMove(0));
    QCOMPARE(idsIn(*album), QList<int>({11, 12, 14}));
    QCOMPARE(album->movingCount(), 2);
    album->previewMove(5);  // past the end: the last place
    QCOMPARE(idsIn(*album), QList<int>({12, 14, 11}));
    album->finishMove();

    QCOMPARE(idsIn(*album), QList<int>({12, 14, 11, 13}));
    QTRY_COMPARE(lastMoveBody(QStringLiteral("trip")).value(QStringLiteral("media_ids")).toArray(),
                 QJsonArray({11, 13}));
    QVERIFY(lastMoveBody(QStringLiteral("trip")).value(QStringLiteral("before_media_id")).isNull());
    QCOMPARE(album->selectedCount(), 2);  // still selected, in their new places
}

// Dragged by its second item, the selection keeps its order around it.
void TestLibrary::putsTheSelectionAroundTheDraggedItem()
{
    m_server->answer("POST", serverUrl + QStringLiteral("/api/v1/albums/trip/order"), fakes::response(204, {}));
    const auto album = openedAlbum(QStringLiteral("trip"), 4);
    album->toggleSelected(0);
    album->toggleSelected(2);

    QVERIFY(album->startMove(2));
    const QList<QUrl> thumbnails = album->movingThumbnailUrls(3);
    QCOMPARE(thumbnails.size(), 2);
    QCOMPARE(thumbnails.first().path(), QStringLiteral("/api/v1/media/13/thumbnail"));  // the dragged one first
    QCOMPARE(idsIn(*album), QList<int>({12, 13, 14}));
    album->previewMove(0);
    album->finishMove();

    QCOMPARE(idsIn(*album), QList<int>({11, 13, 12, 14}));
    QTRY_COMPARE(lastMoveBody(QStringLiteral("trip")).value(QStringLiteral("media_ids")).toArray(),
                 QJsonArray({11, 13}));
    QCOMPARE(lastMoveBody(QStringLiteral("trip")).value(QStringLiteral("before_media_id")).toInt(), 12);
}

// Only a selected item takes the selection along.
void TestLibrary::movesAnUnselectedItemAlone()
{
    m_server->answer("POST", serverUrl + QStringLiteral("/api/v1/albums/trip/order"), fakes::response(204, {}));
    const auto album = openedAlbum(QStringLiteral("trip"), 4);
    album->toggleSelected(0);

    QVERIFY(album->startMove(3));
    QCOMPARE(album->count(), 4);
    album->previewMove(1);
    album->finishMove();

    QCOMPARE(idsIn(*album), QList<int>({11, 14, 12, 13}));
    QTRY_COMPARE(lastMoveBody(QStringLiteral("trip")).value(QStringLiteral("media_ids")).toArray(), QJsonArray({14}));
}

void TestLibrary::sendsNothingWhenDroppedInPlace()
{
    const auto album = openedAlbum(QStringLiteral("trip"), 4);

    QVERIFY(album->startMove(1));
    album->previewMove(3);
    album->previewMove(1);
    album->finishMove();

    QCOMPARE(idsIn(*album), QList<int>({11, 12, 13, 14}));
    QVERIFY(m_server->requestsTo("POST", serverUrl + QStringLiteral("/api/v1/albums/trip/order")).isEmpty());
    QVERIFY(!album->isChangingAlbum());
}

void TestLibrary::movesNoMoreThanTheServerTakes()
{
    const auto album = openedAlbum(QStringLiteral("crowd"), 1001);
    album->toggleSelected(0);
    album->selectRange(1000, false);
    QSignalSpy failed(album.get(), &Library::albumChangeFailed);

    QVERIFY(!album->startMove(5));
    QCOMPARE(failed.size(), 1);
    QCOMPARE(album->movingMediaId(), -1);
    QCOMPARE(album->count(), 1001);

    album->toggleSelected(1000);
    QVERIFY(album->startMove(5));
    QCOMPARE(album->movingCount(), 1000);
    QCOMPARE(failed.size(), 1);
}

void TestLibrary::cancelsAMove()
{
    const auto album = openedAlbum(QStringLiteral("trip"), 4);
    album->toggleSelected(0);
    album->toggleSelected(2);
    QVERIFY(album->startMove(0));
    album->previewMove(2);
    QSignalSpy reset(album.get(), &Library::modelReset);
    QSignalSpy counted(album.get(), &Library::countChanged);

    album->cancelMove();

    QCOMPARE(idsIn(*album), QList<int>({11, 12, 13, 14}));
    QCOMPARE(album->movingMediaId(), -1);
    QCOMPARE(album->selectedCount(), 2);
    QCOMPARE(reset.size(), 0);  // moved back row by row, so the grid can show it
    QCOMPARE(counted.size(), 1);
    album->finishMove();  // e.g. the drop after Escape: nothing left to do
    QVERIFY(m_server->requestsTo("POST", serverUrl + QStringLiteral("/api/v1/albums/trip/order")).isEmpty());
}

void TestLibrary::undoesAMoveTheServerRefuses()
{
    m_server->answer("POST", serverUrl + QStringLiteral("/api/v1/albums/trip/order"), fakes::problem(404, "not_found"));
    const auto album = openedAlbum(QStringLiteral("trip"), 4);
    QSignalSpy failed(album.get(), &Library::albumChangeFailed);

    QVERIFY(album->startMove(0));
    album->previewMove(3);
    album->finishMove();

    QTRY_COMPARE(failed.size(), 1);
    QVERIFY(failed.first().first().toString().startsWith(QStringLiteral("The album's order did not change: ")));
    QCOMPARE(idsIn(*album), QList<int>({11, 12, 13, 14}));
}

// Refused after another album was opened: the old order is not put back into the new album.
void TestLibrary::leavesTheNextAlbumAloneWhenAMoveIsRefused()
{
    m_server->answer("POST", serverUrl + QStringLiteral("/api/v1/albums/trip/order"), fakes::problem(404, "not_found"));
    const auto album = openedAlbum(QStringLiteral("trip"), 4);
    m_server->holdAnswers = true;
    QVERIFY(album->startMove(0));
    album->previewMove(3);
    album->finishMove();
    QTRY_COMPARE(m_server->requestsTo("POST", serverUrl + QStringLiteral("/api/v1/albums/trip/order")).size(), 1);

    album->openAlbum(QStringLiteral("long_trip"));
    QTRY_COMPARE(m_server->requestsTo("GET", mediaUrl).size(), 2);
    m_server->releaseAnswer(1);  // the new album's first page, then the refusal
    QTRY_COMPARE(idsIn(*album), QList<int>({21, 22}));
    m_server->releaseAnswers();
    QTest::qWait(50);

    QCOMPARE(idsIn(*album), QList<int>({21, 22}));
}

// The server puts them after the items not loaded yet; they show again with the last page.
void TestLibrary::dropsWhatGoesToTheUnloadedEnd()
{
    m_server->answer("POST", serverUrl + QStringLiteral("/api/v1/albums/long_trip/order"), fakes::response(204, {}));
    const auto album = openedAlbum(QStringLiteral("long_trip"), 2);
    QVERIFY(album->hasMoreToLoad());

    QVERIFY(album->startMove(0));
    album->previewMove(1);
    album->finishMove();

    QCOMPARE(idsIn(*album), QList<int>{22});
    QTRY_VERIFY(lastMoveBody(QStringLiteral("long_trip")).value(QStringLiteral("before_media_id")).isNull());
}

void TestLibrary::removesTheChosenFromTheAlbum()
{
    m_server->answer("POST",
                     mediaUrl + QStringLiteral("/bulk-tags"),
                     jsonResponse(200, {{QStringLiteral("items"), QJsonArray{imageJson(12)}}}));
    const auto album = openedAlbum(QStringLiteral("trip"), 4);
    QSignalSpy removed(album.get(), &Library::removedFromAlbum);

    album->removeChosenFromAlbum(1);

    QTRY_COMPARE(removed.size(), 1);
    QCOMPARE(removed.first().first().value<QList<server_client::Media>>().first().id, 12);
    QCOMPARE(idsIn(*album), QList<int>({11, 13, 14}));
    const QJsonObject body =
        QJsonDocument::fromJson(m_server->requestsTo("POST", mediaUrl + QStringLiteral("/bulk-tags")).first().body)
            .object();
    QCOMPARE(body.value(QStringLiteral("remove_tags")).toArray(), QJsonArray({QStringLiteral("album:trip")}));
    QCOMPARE(body.value(QStringLiteral("media_ids")).toArray(), QJsonArray({12}));
}

// The waves search has video 9 and image 8, both taken on 2025-07-14; long_trip comes in two pages.
void TestLibrary::countsImagesVideosAndDates()
{
    fakes::logIn(*m_connection);
    m_library->search(QStringLiteral("waves"));
    QTRY_COMPARE(m_library->count(), 2);

    QVERIFY(m_library->allLoaded());
    QCOMPARE(m_library->imageCount(), 1);
    QCOMPARE(m_library->videoCount(), 1);
    QCOMPARE(m_library->firstTakenAt().date(), QDate(2025, 7, 14));
    QCOMPARE(m_library->lastTakenAt().date(), QDate(2025, 7, 14));

    const auto longAlbum = openedAlbum(QStringLiteral("long_trip"), 2);
    QVERIFY(!longAlbum->allLoaded());
    longAlbum->loadMore();
    QTRY_VERIFY(longAlbum->allLoaded());
    QCOMPARE(longAlbum->imageCount(), 3);
}

// Its tag was taken off every image since the album was listed.
void TestLibrary::saysWhenAnAlbumHasNoMedia()
{
    m_library.reset();
    Library album(m_connection.get(), Library::Content::Album);
    fakes::logIn(*m_connection);

    album.openAlbum(QStringLiteral("gone"));

    QTRY_COMPARE(album.errorMessage(), QStringLiteral("The album has no photos or videos any more."));
    QCOMPARE(album.count(), 0);
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestLibrary)
#include "TestLibrary.moc"
