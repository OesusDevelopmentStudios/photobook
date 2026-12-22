/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QTest>

#include "Albums.hpp"
#include "Connection.hpp"
#include "Library.hpp"
#include "LibraryTabs.hpp"
#include "Settings.hpp"
#include "TabContent.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"

namespace photobook::library
{

namespace
{

using connection::Connection;
using fakes::FakeServer;
using server_client::HttpRequest;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString mediaUrl = serverUrl + QStringLiteral("/api/v1/media");
const QString albumsUrl = serverUrl + QStringLiteral("/api/v1/albums");

}  // namespace

// The tabs: Library (media, public ones, oldest first), Comics (albums, by name), Shuffled (media, random); Library
// current.
class TestTabContent : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void namesTheMediaSortsForTheTabs();
    void showsTheCurrentMediaTab();
    void showsTheCurrentAlbumTab();
    void keepsASortChosenInTheSidebarWithTheTab();
    void doesNotShuffleAgainWhenComingBack();

private:
    QString lastQuery(const QString& url) const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<LibraryTabs> m_tabs;
    std::unique_ptr<Library> m_library;
    std::unique_ptr<Albums> m_albums;
    std::unique_ptr<TabContent> m_content;
};

void TestTabContent::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

void TestTabContent::init()
{
    m_content.reset();
    m_albums.reset();
    m_library.reset();
    m_tabs.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_settings->setLibraryTabs(
        {{QStringLiteral("Library"),
          QStringLiteral("media"),
          QStringLiteral("rating:public"),
          QStringLiteral("oldest_first")},
         {QStringLiteral("Comics"), QStringLiteral("albums"), QStringLiteral("category:comic"), QStringLiteral("name")},
         {QStringLiteral("Shuffled"), QStringLiteral("media"), {}, QStringLiteral("random")}});
    m_settings->setCurrentLibraryTab(0);
    m_server = std::make_shared<FakeServer>();
    m_server->answerWith("GET", mediaUrl, [](const HttpRequest&) { return fakes::mediaPageJson({1, 2}, {}, 2); });
    m_server->answerWith("GET", albumsUrl, [](const HttpRequest&) {
        return fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray()}});
    });
    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_tabs = std::make_unique<LibraryTabs>(m_settings.get());
    m_library = std::make_unique<Library>(m_connection.get());
    m_albums = std::make_unique<Albums>(m_connection.get(), m_settings.get());
    m_content = std::make_unique<TabContent>(m_tabs.get(), m_library.get(), m_albums.get());
    QTRY_VERIFY(!m_library->isLoading() && !m_albums->isLoading());
}

QString TestTabContent::lastQuery(const QString& url) const
{
    return fakes::queryValue(m_server->requestsTo("GET", url).last(), QStringLiteral("q"));
}

void TestTabContent::namesTheMediaSortsForTheTabs()
{
    for (const Library::Order order : {Library::Order::NewestFirst,
                                       Library::Order::OldestFirst,
                                       Library::Order::RecentlyAdded,
                                       Library::Order::Random})
    {
        QCOMPARE(Library::orderFromWord(Library::wordOf(order)), order);
    }

    QCOMPARE(Library::wordOf(Library::Order::RecentlyAdded), QStringLiteral("recently_added"));
    QCOMPARE(Library::orderFromWord({}), Library::Order::NewestFirst);
    QCOMPARE(Library::orderFromWord(QStringLiteral("name")), Library::Order::NewestFirst);  // an album tab's
}

void TestTabContent::showsTheCurrentMediaTab()
{
    QCOMPARE(m_library->order(), Library::Order::OldestFirst);
    QCOMPARE(lastQuery(mediaUrl), QStringLiteral("rating:public"));
    QCOMPARE(fakes::queryValue(m_server->requestsTo("GET", mediaUrl).last(), QStringLiteral("order")),
             QStringLiteral("asc"));
}

// The media grid keeps the last media tab's.
void TestTabContent::showsTheCurrentAlbumTab()
{
    m_tabs->setCurrent(1);

    QCOMPARE(m_albums->sort(), Albums::Sort::Name);
    QTRY_COMPARE(lastQuery(albumsUrl), QStringLiteral("category:comic"));
    QCOMPARE(m_library->order(), Library::Order::OldestFirst);
    QCOMPARE(lastQuery(mediaUrl), QStringLiteral("rating:public"));
}

// Each tab its own; a media sort chosen while an album tab is current is no album tab's.
void TestTabContent::keepsASortChosenInTheSidebarWithTheTab()
{
    m_library->setOrder(Library::Order::RecentlyAdded);
    m_tabs->setCurrent(1);
    m_albums->setSort(Albums::Sort::SmallestFirst);
    m_library->search(QStringLiteral("summer"));
    m_tabs->setCurrent(0);

    QCOMPARE(m_tabs->at(0).sort, QStringLiteral("recently_added"));
    QCOMPARE(m_tabs->at(1).sort, QStringLiteral("smallest_first"));
    QCOMPARE(m_library->order(), Library::Order::RecentlyAdded);
    QCOMPARE(m_settings->libraryTabs()->at(1).sort, QStringLiteral("smallest_first"));
}

// Chosen again, random shuffles again: coming back from an album tab is no choice.
void TestTabContent::doesNotShuffleAgainWhenComingBack()
{
    m_tabs->setCurrent(2);
    QCOMPARE(m_library->order(), Library::Order::Random);
    QTRY_VERIFY(!m_library->isLoading());
    const qsizetype asked = m_server->requestsTo("GET", mediaUrl).size();

    m_tabs->setCurrent(1);
    m_tabs->setCurrent(2);
    QTest::qWait(20);

    QCOMPARE(m_server->requestsTo("GET", mediaUrl).size(), asked);
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestTabContent)

#include "TestTabContent.moc"
