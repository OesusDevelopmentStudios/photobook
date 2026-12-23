/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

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
    void keepsTheGridWhenNothingChanged();
    void showsWhyLoadingFailed();
    void emptiesWhenLoggedOut();

private:
    QStringList shownNames() const;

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

QStringList TestAlbums::shownNames() const
{
    QStringList names;
    for (int row = 0; row < m_albums->rowCount(); ++row)
    {
        names.append(m_albums->data(m_albums->index(row), Albums::NameRole).toString());
    }

    return names;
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

    m_connection->logOut();

    QCOMPARE(m_albums->count(), 0);
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestAlbums)

#include "TestAlbums.moc"
