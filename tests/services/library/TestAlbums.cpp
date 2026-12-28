/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <tuple>

#include <KLocalizedString>
#include <QJsonArray>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

#include "Albums.hpp"
#include "Connection.hpp"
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
using fakes::albumJson;
using fakes::FakeServer;
using fakes::jsonResponse;
using server_client::HttpRequest;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString albumsUrl = serverUrl + QStringLiteral("/api/v1/albums");

// Three albums, or four, as after one more was made. The server sends them most recently changed first.
server_client::HttpResponse albumsAnswer(bool withPrivateTrip = false)
{
    QJsonArray items;
    if (withPrivateTrip)
    {
        items.append(albumJson(QStringLiteral("private_trip"), 5, 30, QStringLiteral("2026-11-23T08:00:00Z")));
    }

    items.append(albumJson(QStringLiteral("garden"), 3, 7, QStringLiteral("2026-11-22T10:00:00Z")));
    items.append(albumJson(QStringLiteral("vacation_2015"), 84, 1234, QStringLiteral("2026-11-20T18:03:11Z"), 2));
    items.append(albumJson(QStringLiteral("birthday_party"), 12, 9, QStringLiteral("2026-11-01T12:00:00Z")));
    return jsonResponse(200, {{QStringLiteral("items"), items}});
}

// In the server's order: zoo_trip (a photo album, 2016), comics_one (comic, 2015), garden (none, 2014, or without a
// date as an album whose items one may not see), comics_two (comic, 2013)
server_client::HttpResponse groupableAnswer(bool gardenWithoutDate = false)
{
    QJsonArray items;
    const QList<std::tuple<QString, QString, QString>> albums{
        {QStringLiteral("zoo_trip"), QStringLiteral("category:photo"), QStringLiteral("2016-05-01T10:00:00")},
        {QStringLiteral("comics_one"), QStringLiteral("category:comic"), QStringLiteral("2015-01-01T00:00:00")},
        {QStringLiteral("garden"), {}, QStringLiteral("2014-12-31T23:59:59")},
        {QStringLiteral("comics_two"), QStringLiteral("category:comic"), QStringLiteral("2013-07-14T12:00:00")},
    };
    int cover = 1;
    for (const auto& [tag, category, takenFrom] : albums)
    {
        QJsonObject album = albumJson(tag, 2, cover++, QStringLiteral("2026-11-22T10:00:00Z"));
        album.insert(QStringLiteral("tags"),
                     category.isEmpty() ? QJsonArray() : QJsonArray{category, QStringLiteral("meta:x")});
        album.insert(QStringLiteral("taken_from"),
                     gardenWithoutDate && tag == QLatin1String("garden") ? QJsonValue() : QJsonValue(takenFrom));
        items.append(album);
    }

    return jsonResponse(200, {{QStringLiteral("items"), items}});
}

}  // namespace

class TestAlbums : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void loadsOnceLoggedIn();
    void givesTheGridWhatItShows();
    void asksTheServerForEachSort();
    void searchesOnTheServer();
    void showsAnAlbumsNameAndItsTag();
    void namesItsSortsForTheTabs();
    void searchesInsideTheTab();
    void showsATabInOneLoad();
    void ignoresTheAnswerToAnOlderLoad();
    void namesItsGroupingsForTheTabs();
    void groupsByCategoryInTheirOrder();
    void groupsByYearOnlyWhenSortedByDate();
    void changesOnlyTheHeadingsWhenTheOrderStays();
    void keepsTheServersOrderInEachCategory();
    void keepsTheGridWhenNothingChanged();
    void showsWhyLoadingFailed();
    void emptiesWhenLoggedOut();
    void selectsAlbumsAndRanges();
    void keepsTheSelectionWhileTheAlbumsStay();
    void aNewSearchEmptiesTheSelection();
    void showsChangedAlbumsInPlace();
    void movesAnAlbumToItsNewCategory();

private:
    QStringList shownNames() const;
    QStringList shownGroups() const;
    QStringList selectedTags() const;       // as the bulk editor gets them
    QStringList tagsShownSelected() const;  // as the grid shows them

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Albums> m_albums;
};

void TestAlbums::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

// Logged in from the last run: the kept token is checked at start.
void TestAlbums::init()
{
    m_albums.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) { return albumsAnswer(); });

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    m_albums = std::make_unique<Albums>(m_connection.get(), m_settings.get());
}

QStringList TestAlbums::shownGroups() const
{
    QStringList groups;
    for (int row = 0; row < m_albums->rowCount(); ++row)
    {
        groups.append(m_albums->data(m_albums->index(row), Albums::GroupRole).toString());
    }

    return groups;
}

QStringList TestAlbums::shownNames() const
{
    QStringList names;
    for (int row = 0; row < m_albums->rowCount(); ++row)
    {
        names.append(m_albums->data(m_albums->index(row), Albums::NameRole).toString());
    }

    return names;
}

QStringList TestAlbums::selectedTags() const
{
    QStringList tags;
    for (const server_client::Album& album : m_albums->selectedAlbums())
    {
        tags.append(album.tag);
    }

    return tags;
}

QStringList TestAlbums::tagsShownSelected() const
{
    QStringList tags;
    for (int row = 0; row < m_albums->rowCount(); ++row)
    {
        if (m_albums->data(m_albums->index(row), Albums::SelectedRole).toBool())
        {
            tags.append(m_albums->data(m_albums->index(row), Albums::TagRole).toString());
        }
    }

    return tags;
}

void TestAlbums::loadsOnceLoggedIn()
{
    QCOMPARE(m_albums->count(), 0);  // not logged in yet

    fakes::logIn(*m_connection);

    QTRY_COMPARE(m_albums->count(), 3);
    QVERIFY(!m_albums->isLoading());
    QCOMPARE(m_albums->sort(), Albums::Sort::RecentlyChanged);
    QCOMPARE(
        shownNames(),
        QStringList({QStringLiteral("garden"), QStringLiteral("vacation 2015"), QStringLiteral("birthday party")}));
}

void TestAlbums::givesTheGridWhatItShows()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);

    const QModelIndex vacation = m_albums->index(1);

    QCOMPARE(m_albums->data(vacation, Albums::NameRole).toString(), QStringLiteral("vacation 2015"));
    QCOMPARE(m_albums->data(vacation, Albums::MediaCountRole).toInt(), 84);
    QCOMPARE(m_albums->albumAt(vacation.row())->lastChangedAt,
             QDateTime(QDate(2026, 11, 20), QTime(18, 3, 11), QTimeZone::UTC));
    // The cover's thumbnail, at its revision, so a turned cover is not shown from an old cache
    const QUrl cover = m_albums->data(vacation, Albums::CoverUrlRole).toUrl();
    QCOMPARE(cover.path(), QStringLiteral("/api/v1/media/1234/thumbnail"));
    QCOMPARE(QUrlQuery(cover).queryItemValue(QStringLiteral("size")), QStringLiteral("256"));
    QCOMPARE(QUrlQuery(cover).queryItemValue(QStringLiteral("rev")), QStringLiteral("2"));
    const QUrl largeCover = m_albums->data(vacation, Albums::LargeCoverUrlRole).toUrl();
    QCOMPARE(QUrlQuery(largeCover).queryItemValue(QStringLiteral("size")), QStringLiteral("1024"));
    QVERIFY(m_albums->albumAt(1).has_value());
    QCOMPARE(m_albums->albumAt(3), std::nullopt);
    QCOMPARE(m_albums->roleNames().value(Albums::CoverUrlRole), QByteArray("coverUrl"));
}

// The server sorts: each sort is a new request, and the albums come in its order.
void TestAlbums::asksTheServerForEachSort()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);
    const QList<std::tuple<Albums::Sort, QString, QString>> sorts{
        {Albums::Sort::NewestFirst, QStringLiteral("taken_at"), QStringLiteral("desc")},
        {Albums::Sort::OldestFirst, QStringLiteral("taken_at"), QStringLiteral("asc")},
        {Albums::Sort::LargestFirst, QStringLiteral("media_count"), QStringLiteral("desc")},
        {Albums::Sort::SmallestFirst, QStringLiteral("media_count"), QStringLiteral("asc")},
        {Albums::Sort::Name, QStringLiteral("name"), QStringLiteral("asc")},
        {Albums::Sort::RecentlyChanged, QStringLiteral("last_changed"), QStringLiteral("desc")},
    };

    for (const auto& [sort, sortName, order] : sorts)
    {
        m_albums->setSort(sort);
        QTRY_VERIFY(!m_albums->isLoading());
        const QUrlQuery asked(m_server->requestsTo("GET", albumsUrl).last().url);
        QCOMPARE(asked.queryItemValue(QStringLiteral("sort")), sortName);
        QCOMPARE(asked.queryItemValue(QStringLiteral("order")), order);
    }

    QCOMPARE(m_server->requestsTo("GET", albumsUrl).size(), 7);
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) { return albumsAnswer(true); });
    m_albums->setSort(Albums::Sort::Name);
    QTRY_COMPARE(m_albums->albumAt(0)->tag, QStringLiteral("private_trip"));  // as the server sent them
}

void TestAlbums::searchesOnTheServer()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);
    QSignalSpy searchChanged(m_albums.get(), &Albums::searchTextChanged);

    m_albums->search(QStringLiteral(" category:comic party "));

    QCOMPARE(m_albums->searchText(), QStringLiteral("category:comic party"));
    QCOMPARE(searchChanged.size(), 1);
    QTRY_VERIFY(!m_albums->isLoading());
    const QUrlQuery asked(m_server->requestsTo("GET", albumsUrl).last().url);
    QCOMPARE(asked.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded), QStringLiteral("category:comic party"));
    m_albums->search(QStringLiteral("category:comic party"));  // the same again
    QCOMPARE(m_server->requestsTo("GET", albumsUrl).size(), 2);
}

void TestAlbums::showsAnAlbumsNameAndItsTag()
{
    QJsonObject florida =
        albumJson(QStringLiteral("vacation_2015"), 84, 1234, QStringLiteral("2026-11-20T18:03:11Z"), 2);
    florida.insert(QStringLiteral("name"), QStringLiteral("Sun_and Sea"));
    m_server->answerWith("GET", albumsUrl, [florida](const HttpRequest&) {
        return jsonResponse(200, {{QStringLiteral("items"), QJsonArray{florida}}});
    });
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 1);

    QCOMPARE(shownNames(), QStringList({QStringLiteral("Sun_and Sea")}));  // as it was typed
    QCOMPARE(m_albums->data(m_albums->index(0), Albums::TagRole).toString(), QStringLiteral("vacation_2015"));
}

// As the tabs keep them; "size" is from before there were more sorts.
void TestAlbums::namesItsSortsForTheTabs()
{
    for (const Albums::Sort sort : {Albums::Sort::RecentlyChanged,
                                    Albums::Sort::NewestFirst,
                                    Albums::Sort::OldestFirst,
                                    Albums::Sort::LargestFirst,
                                    Albums::Sort::SmallestFirst,
                                    Albums::Sort::Name})
    {
        QCOMPARE(Albums::sortFromWord(Albums::wordOf(sort)), sort);
    }

    QCOMPARE(Albums::wordOf(Albums::Sort::SmallestFirst), QStringLiteral("smallest_first"));
    QCOMPARE(Albums::sortFromWord(QStringLiteral("size")), Albums::Sort::LargestFirst);
    QCOMPARE(Albums::sortFromWord({}), Albums::Sort::RecentlyChanged);
    QCOMPARE(Albums::sortFromWord(QStringLiteral("random")), Albums::Sort::RecentlyChanged);  // a media tab's
}

// The user's search, then the tab's filter
void TestAlbums::searchesInsideTheTab()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);

    m_albums->showTab(QStringLiteral("category:comic"), {}, m_albums->sort());
    QTRY_VERIFY(!m_albums->isLoading());
    const QString onlyTab = fakes::queryValue(m_server->requestsTo("GET", albumsUrl).last(), QStringLiteral("q"));
    m_albums->search(QStringLiteral("party"));
    QTRY_VERIFY(!m_albums->isLoading());
    const QString both = fakes::queryValue(m_server->requestsTo("GET", albumsUrl).last(), QStringLiteral("q"));
    m_albums->showTab(QStringLiteral("category:comic"), QStringLiteral("party"), m_albums->sort());  // the same again

    QCOMPARE(onlyTab, QStringLiteral("category:comic"));
    QCOMPARE(both, QStringLiteral("party category:comic"));
    QCOMPARE(m_albums->searchText(), QStringLiteral("party"));  // what the user typed, without the tab's
    QCOMPARE(m_server->requestsTo("GET", albumsUrl).size(), 3);
}

// Its filter, the text searched in it and its sort: the field and the sort box follow.
void TestAlbums::showsATabInOneLoad()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);
    const qsizetype asked = m_server->requestsTo("GET", albumsUrl).size();
    QSignalSpy searchTextChanged(m_albums.get(), &Albums::searchTextChanged);
    QSignalSpy sortChanged(m_albums.get(), &Albums::sortChanged);

    m_albums->showTab(QStringLiteral("category:comic"), QStringLiteral(" party "), Albums::Sort::Name);
    QTRY_VERIFY(!m_albums->isLoading());
    QTest::qWait(20);

    QCOMPARE(m_server->requestsTo("GET", albumsUrl).size(), asked + 1);
    QCOMPARE(fakes::queryValue(m_server->requestsTo("GET", albumsUrl).last(), QStringLiteral("q")),
             QStringLiteral("party category:comic"));
    QCOMPARE(m_albums->searchText(), QStringLiteral("party"));
    QCOMPARE(m_albums->sort(), Albums::Sort::Name);
    QCOMPARE(searchTextChanged.size(), 1);
    QCOMPARE(sortChanged.size(), 1);
}

void TestAlbums::namesItsGroupingsForTheTabs()
{
    for (const Albums::Grouping grouping : {Albums::Grouping::None, Albums::Grouping::Year, Albums::Grouping::Category})
    {
        QCOMPARE(Albums::groupingFromWord(Albums::wordOf(grouping)), grouping);
    }

    QCOMPARE(Albums::wordOf(Albums::Grouping::Category), QStringLiteral("category"));
    QCOMPARE(Albums::wordOf(Albums::Grouping::None), QString());
    QCOMPARE(Albums::groupingFromWord(QStringLiteral("month")), Albums::Grouping::None);  // a media tab's
}

// A to Z, those without one last, each in the server's order; also after the next load
void TestAlbums::groupsByCategoryInTheirOrder()
{
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) { return groupableAnswer(); });
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 4);
    const QStringList ungrouped = shownGroups();

    m_albums->setGrouping(Albums::Grouping::Category);
    const QStringList names = shownNames();
    const QString zooTag = m_albums->albumAt(1)->tag;
    m_albums->reload();
    QTRY_VERIFY(!m_albums->isLoading());

    QCOMPARE(ungrouped, QStringList(4, QString()));
    QCOMPARE(names,
             QStringList({QStringLiteral("comics one"),
                          QStringLiteral("comics two"),
                          QStringLiteral("zoo trip"),
                          QStringLiteral("garden")}));
    QCOMPARE(zooTag, QStringLiteral("comics_two"));  // rows as shown
    QCOMPARE(shownNames(), names);
    QCOMPARE(shownGroups(),
             QStringList({QStringLiteral("comic"),
                          QStringLiteral("comic"),
                          QStringLiteral("photo"),
                          QStringLiteral("No category")}));
    QCOMPARE(m_albums->roleNames().value(Albums::GroupRole), QByteArray("group"));
}

// By the oldest item of each, under a sort by it; the year chosen stays for when it is shown again.
void TestAlbums::groupsByYearOnlyWhenSortedByDate()
{
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) { return groupableAnswer(true); });
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 4);
    QSignalSpy groupingChanged(m_albums.get(), &Albums::groupingChanged);

    m_albums->setGrouping(Albums::Grouping::Year);
    const Albums::Grouping shownFirst = m_albums->shownGrouping();
    const QStringList groupsFirst = shownGroups();
    m_albums->setSort(Albums::Sort::NewestFirst);
    const Albums::Grouping shownByDate = m_albums->shownGrouping();
    QTRY_VERIFY(!m_albums->isLoading());
    const QStringList groupsByDate = shownGroups();
    m_albums->setSort(Albums::Sort::Name);

    QCOMPARE(shownFirst, Albums::Grouping::None);
    QCOMPARE(groupsFirst, QStringList(4, QString()));
    QCOMPARE(shownByDate, Albums::Grouping::Year);
    QCOMPARE(groupsByDate,
             QStringList({QStringLiteral("2016"), QStringLiteral("2015"), QString(), QStringLiteral("2013")}));
    QCOMPARE(m_albums->shownGrouping(), Albums::Grouping::None);
    QCOMPARE(shownGroups(), QStringList(4, QString()));
    QCOMPARE(m_albums->grouping(), Albums::Grouping::Year);
    QCOMPARE(groupingChanged.size(), 3);  // chosen, shown, no longer shown
}

// Another order is a new list for the grid; the same order only other headings, without a load.
void TestAlbums::changesOnlyTheHeadingsWhenTheOrderStays()
{
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) { return groupableAnswer(); });
    fakes::logIn(*m_connection);
    m_albums->setSort(Albums::Sort::NewestFirst);
    QTRY_COMPARE(m_albums->count(), 4);
    QTRY_VERIFY(!m_albums->isLoading());
    const qsizetype loads = m_server->requestsTo("GET", albumsUrl).size();
    QSignalSpy reset(m_albums.get(), &Albums::modelReset);
    QSignalSpy dataChanged(m_albums.get(), &Albums::dataChanged);
    QSignalSpy groupingChanged(m_albums.get(), &Albums::groupingChanged);

    m_albums->setGrouping(Albums::Grouping::Year);
    m_albums->setGrouping(Albums::Grouping::Year);
    const qsizetype resetForYears = reset.size();
    m_albums->setGrouping(Albums::Grouping::Category);
    QTest::qWait(20);

    QCOMPARE(resetForYears, 0);
    QCOMPARE(dataChanged.size(), 1);
    QCOMPARE(dataChanged.at(0).at(2).value<QList<int>>(), QList<int>({Albums::GroupRole}));
    QCOMPARE(reset.size(), 1);
    QCOMPARE(groupingChanged.size(), 2);
    QCOMPARE(m_server->requestsTo("GET", albumsUrl).size(), loads);
}

// Many: a sort that is not stable would mix them.
void TestAlbums::keepsTheServersOrderInEachCategory()
{
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) {
        QJsonArray items;
        for (int number = 0; number < 40; ++number)
        {
            QJsonObject album = albumJson(
                QStringLiteral("album_%1").arg(number), 1, number + 1, QStringLiteral("2026-11-22T10:00:00Z"));
            album.insert(
                QStringLiteral("tags"),
                QJsonArray{number % 2 == 0 ? QStringLiteral("category:photo") : QStringLiteral("category:comic")});
            items.append(album);
        }

        return jsonResponse(200, {{QStringLiteral("items"), items}});
    });
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 40);

    m_albums->setGrouping(Albums::Grouping::Category);

    for (int row = 0; row < 40; ++row)
    {
        const int number = row < 20 ? row * 2 + 1 : (row - 20) * 2;  // the comics, then the photos
        QCOMPARE(m_albums->albumAt(row)->tag, QStringLiteral("album_%1").arg(number));
    }
}

void TestAlbums::ignoresTheAnswerToAnOlderLoad()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);
    m_server->holdAnswers = true;
    m_albums->reload();
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) { return albumsAnswer(true); });
    m_albums->reload();
    QTRY_COMPARE(m_server->requestsTo("GET", albumsUrl).size(), 3);

    m_server->releaseAnswer(1);  // the newer answer first…
    m_server->releaseAnswers();  // …and the older one after it

    QTRY_COMPARE(m_albums->count(), 4);
    QTest::qWait(50);
    QCOMPARE(m_albums->count(), 4);
    QVERIFY(!m_albums->isLoading());
}

// The tab reloads whenever it is shown, e.g. back from the viewer: the grid keeps its place.
void TestAlbums::keepsTheGridWhenNothingChanged()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);
    QSignalSpy reset(m_albums.get(), &Albums::modelReset);

    m_albums->reload();
    QTRY_VERIFY(!m_albums->isLoading());

    QCOMPARE(reset.size(), 0);
    QCOMPARE(m_server->requestsTo("GET", albumsUrl).size(), 2);
}

void TestAlbums::showsWhyLoadingFailed()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) {
        return jsonResponse(500,
                            {{QStringLiteral("type"), QStringLiteral("t")},
                             {QStringLiteral("title"), QStringLiteral("Internal error")},
                             {QStringLiteral("status"), 500},
                             {QStringLiteral("code"), QStringLiteral("internal")},
                             {QStringLiteral("detail"), QStringLiteral("The database is locked.")}});
    });

    m_albums->reload();

    QTRY_COMPARE(m_albums->errorMessage(), QStringLiteral("Internal error. The database is locked."));
    QCOMPARE(m_albums->count(), 3);
    QVERIFY(!m_albums->isLoading());

    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) { return albumsAnswer(); });
    m_albums->reload();

    QVERIFY(m_albums->errorMessage().isEmpty());
}

void TestAlbums::emptiesWhenLoggedOut()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);

    m_albums->toggleSelected(0);
    QSignalSpy selection(m_albums.get(), &Albums::selectionChanged);

    m_connection->logOut();

    QCOMPARE(m_albums->count(), 0);
    QVERIFY(!m_albums->isSelecting());
    QCOMPARE(m_albums->selectedCount(), 0);
    QCOMPARE(selection.size(), 1);
}

// garden, vacation_2015, birthday_party
void TestAlbums::selectsAlbumsAndRanges()
{
    const QString garden = QStringLiteral("garden");
    const QString vacation = QStringLiteral("vacation_2015");
    const QString birthday = QStringLiteral("birthday_party");
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);
    QSignalSpy selecting(m_albums.get(), &Albums::selectingChanged);
    QSignalSpy selection(m_albums.get(), &Albums::selectionChanged);
    QSignalSpy changed(m_albums.get(), &Albums::dataChanged);

    m_albums->toggleSelected(2);
    QVERIFY(m_albums->isSelecting());
    QCOMPARE(selecting.size(), 1);
    QCOMPARE(selection.size(), 1);
    QCOMPARE(changed.size(), 1);
    QCOMPARE(tagsShownSelected(), QStringList{birthday});

    m_albums->selectRange(1, false);
    QCOMPARE(tagsShownSelected(), QStringList({vacation, birthday}));
    m_albums->selectRange(3, false);  // not there
    QCOMPARE(selectedTags(), QStringList({vacation, birthday}));

    m_albums->toggleSelected(0);
    m_albums->toggleSelected(2);
    QCOMPARE(selectedTags(), QStringList({garden, vacation}));
    m_albums->selectRange(2, true);  // from the one clicked last
    QCOMPARE(selectedTags(), QStringList({garden, vacation, birthday}));
    m_albums->selectRange(1, false);  // from there again
    QCOMPARE(selectedTags(), QStringList({vacation, birthday}));

    m_albums->clearSelection();
    QVERIFY(m_albums->isSelecting());
    QCOMPARE(m_albums->selectedCount(), 0);
    m_albums->selectRange(1, false);  // no start: this one alone
    QCOMPARE(selectedTags(), QStringList{vacation});

    m_albums->stopSelecting();
    QVERIFY(!m_albums->isSelecting());
    QVERIFY(selectedTags().isEmpty() && tagsShownSelected().isEmpty());
    m_albums->startSelecting();
    QVERIFY(m_albums->isSelecting() && selectedTags().isEmpty());
}

// Reloaded, e.g. after an upload, and in another order or group; one that is gone leaves it.
void TestAlbums::keepsTheSelectionWhileTheAlbumsStay()
{
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) { return albumsAnswer(true); });
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 4);
    m_albums->toggleSelected(0);  // private_trip
    m_albums->toggleSelected(1);  // garden, where a range would start
    QSignalSpy selection(m_albums.get(), &Albums::selectionChanged);

    m_albums->setSort(Albums::Sort::Name);
    QTRY_VERIFY(!m_albums->isLoading());
    QCOMPARE(selectedTags(), QStringList({QStringLiteral("private_trip"), QStringLiteral("garden")}));

    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) { return albumsAnswer(); });
    m_albums->reload();
    QTRY_COMPARE(m_albums->count(), 3);

    QVERIFY(m_albums->isSelecting());
    QCOMPARE(selectedTags(), QStringList{QStringLiteral("garden")});
    QCOMPARE(m_albums->selectedCount(), 1);
    QCOMPARE(selection.size(), 1);
    m_albums->selectRange(1, false);  // garden is the first one now
    QCOMPARE(selectedTags(), QStringList({QStringLiteral("garden"), QStringLiteral("vacation_2015")}));
}

// Also another tab; both go on selecting.
void TestAlbums::aNewSearchEmptiesTheSelection()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);

    m_albums->toggleSelected(0);
    m_albums->search(QStringLiteral("trip"));
    QCOMPARE(m_albums->selectedCount(), 0);
    QVERIFY(m_albums->isSelecting());
    QTRY_VERIFY(!m_albums->isLoading());

    m_albums->toggleSelected(0);
    m_albums->showTab(QStringLiteral("category:comic"), QStringLiteral("trip"), m_albums->sort());
    QCOMPARE(m_albums->selectedCount(), 0);
    QTRY_VERIFY(!m_albums->isLoading());

    m_albums->toggleSelected(0);
    m_albums->showTab(QStringLiteral("category:comic"), QStringLiteral("trip"), Albums::Sort::Name);
    QCOMPARE(m_albums->selectedCount(), 1);  // only sorted
}

void TestAlbums::showsChangedAlbumsInPlace()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);
    m_albums->toggleSelected(1);
    QSignalSpy reset(m_albums.get(), &Albums::modelReset);
    QSignalSpy changed(m_albums.get(), &Albums::dataChanged);
    QSignalSpy selection(m_albums.get(), &Albums::selectionChanged);
    server_client::Album vacation = *m_albums->albumAt(1);
    vacation.tags = QStringList{QStringLiteral("general:sunny")};
    server_client::Album unknown = vacation;
    unknown.tag = QStringLiteral("nowhere");

    m_albums->replaceAlbums({vacation, unknown});

    QCOMPARE(m_albums->count(), 3);
    QCOMPARE(m_albums->albumAt(1)->tags, vacation.tags);
    QCOMPARE(m_albums->selectedAlbums().first().tags, vacation.tags);
    QCOMPARE(reset.size(), 0);
    QCOMPARE(changed.size(), 1);
    QCOMPARE(selection.size(), 1);

    m_albums->replaceAlbums({vacation});  // nothing new

    QCOMPARE(changed.size(), 1);
}

void TestAlbums::movesAnAlbumToItsNewCategory()
{
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) { return groupableAnswer(); });
    fakes::logIn(*m_connection);
    m_albums->setGrouping(Albums::Grouping::Category);
    QTRY_COMPARE(shownGroups(),
                 QStringList({QStringLiteral("comic"),
                              QStringLiteral("comic"),
                              QStringLiteral("photo"),
                              QStringLiteral("No category")}));
    m_albums->toggleSelected(3);
    server_client::Album garden = *m_albums->albumAt(3);
    garden.tags = QStringList{QStringLiteral("category:comic")};

    m_albums->replaceAlbums({garden});

    QCOMPARE(m_albums->albumAt(1)->tag, QStringLiteral("garden"));  // as the server sorted them, between the comics
    QCOMPARE(tagsShownSelected(), QStringList{QStringLiteral("garden")});
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestAlbums)

#include "TestAlbums.moc"
