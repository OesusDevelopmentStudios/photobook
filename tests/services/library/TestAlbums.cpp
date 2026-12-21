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
using fakes::FakeServer;
using fakes::jsonResponse;
using server_client::HttpRequest;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString albumsUrl = serverUrl + QStringLiteral("/api/v1/albums");
const QString vacationUrl = albumsUrl + QStringLiteral("/vacation_2015");

// Named after its tag, as until somebody names it
QJsonObject albumJson(const QString& tag, int mediaCount, int coverId, int coverRevision, const QString& lastChanged)
{
    return {
        {QStringLiteral("tag"), tag},
        {QStringLiteral("name"), QString(tag).replace(QLatin1Char('_'), QLatin1Char(' '))},
        {QStringLiteral("media_count"), mediaCount},
        {QStringLiteral("cover"),
         QJsonObject{{QStringLiteral("id"), coverId},
                     {QStringLiteral("thumbnail"),
                      fakes::mediaLinksJson(coverId, coverRevision).value(QStringLiteral("thumbnail"))}}},
        {QStringLiteral("last_changed_at"), lastChanged},
    };
}

// Three albums, or four, as after one more was made. The server sends them most recently changed first.
server_client::HttpResponse albumsAnswer(bool withPrivateTrip = false)
{
    QJsonArray items;
    if (withPrivateTrip)
    {
        items.append(albumJson(QStringLiteral("private_trip"), 5, 30, 0, QStringLiteral("2026-11-23T08:00:00Z")));
    }

    items.append(albumJson(QStringLiteral("garden"), 3, 7, 0, QStringLiteral("2026-11-22T10:00:00Z")));
    items.append(albumJson(QStringLiteral("vacation_2015"), 84, 1234, 2, QStringLiteral("2026-11-20T18:03:11Z")));
    items.append(albumJson(QStringLiteral("birthday_party"), 12, 9, 0, QStringLiteral("2026-11-01T12:00:00Z")));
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
    void sortsByNameAndSize();
    void filtersByName();
    void showsAnAlbumsNameAndFindsItByItsTagToo();
    void remembersTheSort();
    void ignoresTheAnswerToAnOlderLoad();
    void keepsTheGridWhenNothingChanged();
    void showsWhyLoadingFailed();
    void emptiesWhenLoggedOut();
    void renamesAnAlbumForEveryone();
    void saysWhenTheNewNameIsTaken();
    void knowsAnAlbumByItsShownName();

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

void TestAlbums::sortsByNameAndSize()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);

    m_albums->setSort(Albums::Sort::Name);
    QCOMPARE(
        shownNames(),
        QStringList({QStringLiteral("birthday party"), QStringLiteral("garden"), QStringLiteral("vacation 2015")}));

    m_albums->setSort(Albums::Sort::Size);
    QCOMPARE(
        shownNames(),
        QStringList({QStringLiteral("vacation 2015"), QStringLiteral("birthday party"), QStringLiteral("garden")}));
    QCOMPARE(m_server->requestsTo("GET", albumsUrl).size(), 1);  // sorted here, not asked again
}

void TestAlbums::filtersByName()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);

    m_albums->setFilterText(QStringLiteral("Party"));
    QCOMPARE(shownNames(), QStringList({QStringLiteral("birthday party")}));

    m_albums->setFilterText(QStringLiteral("birthday_p"));  // as the tag is written
    QCOMPARE(shownNames(), QStringList({QStringLiteral("birthday party")}));

    m_albums->setFilterText(QStringLiteral("a"));
    QCOMPARE(
        shownNames(),
        QStringList({QStringLiteral("garden"), QStringLiteral("vacation 2015"), QStringLiteral("birthday party")}));

    m_albums->setFilterText(QStringLiteral("nothing like it"));
    QCOMPARE(m_albums->count(), 0);
    QCOMPARE(m_albums->totalCount(), 3);  // "No album matches", not "No albums yet"
}

void TestAlbums::showsAnAlbumsNameAndFindsItByItsTagToo()
{
    QJsonObject florida =
        albumJson(QStringLiteral("vacation_2015"), 84, 1234, 2, QStringLiteral("2026-11-20T18:03:11Z"));
    florida.insert(QStringLiteral("name"), QStringLiteral("Sun_and Sea"));
    m_server->answerWith("GET", albumsUrl, [florida](const HttpRequest&) {
        return jsonResponse(200, {{QStringLiteral("items"), QJsonArray{florida}}});
    });
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 1);

    QCOMPARE(shownNames(), QStringList({QStringLiteral("Sun_and Sea")}));  // as it was typed
    QCOMPARE(m_albums->data(m_albums->index(0), Albums::TagRole).toString(), QStringLiteral("vacation_2015"));
    for (const QString& text : {QStringLiteral("sea"), QStringLiteral("cation 20")})
    {
        m_albums->setFilterText(text);
        QCOMPARE(m_albums->count(), 1);
    }

    m_albums->setFilterText(QStringLiteral("garden"));
    QCOMPARE(m_albums->count(), 0);
}

void TestAlbums::remembersTheSort()
{
    m_albums->setSort(Albums::Sort::Size);
    m_albums->setFilterText(QStringLiteral("garden"));

    const Albums nextRun(m_connection.get(), m_settings.get());
    fakes::logIn(*m_connection);

    QCOMPARE(nextRun.sort(), Albums::Sort::Size);
    QVERIFY(nextRun.filterText().isEmpty());
    QTRY_COMPARE(nextRun.count(), 3);
    QCOMPARE(nextRun.albumAt(0)->tag, QStringLiteral("vacation_2015"));  // the largest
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
    QCOMPARE(m_albums->totalCount(), 0);
}

// The server writes the name its way; the list loads again for it.
void TestAlbums::renamesAnAlbumForEveryone()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);
    m_server->answer("PATCH", vacationUrl, jsonResponse(200, {{QStringLiteral("tag"), QStringLiteral("summer_trip")}}));
    QSignalSpy renamed(m_albums.get(), &Albums::albumRenamed);
    m_server->holdAnswers = true;

    m_albums->renameAlbum(QStringLiteral("vacation_2015"), QStringLiteral("Summer trip"));

    QTRY_COMPARE(m_server->requestsTo("PATCH", vacationUrl).size(), 1);
    QVERIFY(m_albums->isRenaming());
    m_server->holdAnswers = false;
    m_server->releaseAnswers();
    QTRY_COMPARE(renamed.size(), 1);
    QCOMPARE(renamed.at(0).at(0).toString(), QStringLiteral("vacation_2015"));
    QCOMPARE(renamed.at(0).at(1).toString(), QStringLiteral("summer_trip"));
    QVERIFY(!m_albums->isRenaming());
    QCOMPARE(m_server->requestsTo("GET", albumsUrl).size(), 2);
}

void TestAlbums::saysWhenTheNewNameIsTaken()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_albums->count(), 3);
    m_server->answer("PATCH",
                     vacationUrl,
                     jsonResponse(409,
                                  {{QStringLiteral("type"), QStringLiteral("t")},
                                   {QStringLiteral("title"), QStringLiteral("Album exists")},
                                   {QStringLiteral("status"), 409},
                                   {QStringLiteral("code"), QStringLiteral("album_exists")}}));
    QSignalSpy failed(m_albums.get(), &Albums::renameFailed);
    QSignalSpy renamed(m_albums.get(), &Albums::albumRenamed);

    m_albums->renameAlbum(QStringLiteral("vacation_2015"), QStringLiteral("garden "));

    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(0).toString(), QStringLiteral("There is an album called “garden” already."));
    QCOMPARE(renamed.size(), 0);
    QVERIFY(!m_albums->isRenaming());
    QCOMPARE(m_server->requestsTo("GET", albumsUrl).size(), 1);
}

void TestAlbums::knowsAnAlbumByItsShownName()
{
    QVERIFY(Albums::isSameAlbum(QStringLiteral("vacation_2015"), QStringLiteral("Vacation 2015")));
    QVERIFY(!Albums::isSameAlbum(QStringLiteral("vacation_2015"), QStringLiteral("vacation_2016")));
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestAlbums)

#include "TestAlbums.moc"
