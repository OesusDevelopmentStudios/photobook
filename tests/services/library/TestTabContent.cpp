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
    void keepsEachTabsSearch();
    void searchesOnceForAnotherTab();
    void keepsTheSearchWithAMovedTab();
    void keepsTheSearchWhenAnotherTabGoes();
    void dropsTheSearchOfATabOfAnotherKind();
    void startsANewTabWithoutASearch();
    void keepsTheSearchOfAnEditedTab();
    void keepsNoSearchOfTheOtherGrid();
    void groupsAsTheTabDoes();
    void keepsAGroupChosenInTheSidebarWithTheTab();
    void groupsTheAlbumsAsTheTabDoes();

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

// Until the app closes: the settings know nothing of it.
void TestTabContent::keepsEachTabsSearch()
{
    m_library->search(QStringLiteral("summer"));
    m_tabs->setCurrent(1);
    m_albums->search(QStringLiteral("party"));
    m_tabs->setCurrent(2);
    const QString otherSearch = m_library->searchText();
    m_tabs->setCurrent(0);
    const QString mediaSearch = m_library->searchText();
    m_tabs->setCurrent(1);

    QCOMPARE(otherSearch, QString());
    QCOMPARE(mediaSearch, QStringLiteral("summer"));
    QTRY_COMPARE(lastQuery(mediaUrl), QStringLiteral("summer rating:public"));
    QCOMPARE(m_albums->searchText(), QStringLiteral("party"));
    QTRY_COMPARE(lastQuery(albumsUrl), QStringLiteral("party category:comic"));
    QCOMPARE(m_settings->libraryTabs()->at(0).query, QStringLiteral("rating:public"));
}

// Its filter, search and sort together; the tab left behind keeps its sort.
void TestTabContent::searchesOnceForAnotherTab()
{
    m_library->search(QStringLiteral("summer"));
    QTRY_VERIFY(!m_library->isLoading());
    const qsizetype asked = m_server->requestsTo("GET", mediaUrl).size();

    m_tabs->setCurrent(2);
    QTRY_VERIFY(!m_library->isLoading());
    QTest::qWait(20);

    QCOMPARE(m_server->requestsTo("GET", mediaUrl).size(), asked + 1);
    QCOMPARE(lastQuery(mediaUrl), QString());
    QCOMPARE(m_tabs->at(0).sort, QStringLiteral("oldest_first"));
    QCOMPARE(m_tabs->at(2).sort, QStringLiteral("random"));
}

void TestTabContent::keepsTheSearchWithAMovedTab()
{
    m_library->search(QStringLiteral("summer"));
    QVERIFY(m_tabs->startMove(0));
    m_tabs->previewMove(2);
    m_tabs->finishMove();
    m_tabs->setCurrent(1);
    const QString otherSearch = m_library->searchText();
    m_tabs->setCurrent(2);
    const QString movedSearch = m_library->searchText();
    QVERIFY(m_tabs->startMove(2));
    m_tabs->previewMove(0);
    m_tabs->finishMove();
    m_tabs->setCurrent(2);
    const QString otherSearchAfterwards = m_library->searchText();
    m_tabs->setCurrent(0);

    QCOMPARE(otherSearch, QString());
    QCOMPARE(movedSearch, QStringLiteral("summer"));
    QCOMPARE(otherSearchAfterwards, QString());
    QCOMPARE(m_tabs->at(0).name, QStringLiteral("Library"));
    QCOMPARE(m_library->searchText(), QStringLiteral("summer"));
}

void TestTabContent::keepsTheSearchWhenAnotherTabGoes()
{
    m_tabs->setCurrent(2);
    m_library->search(QStringLiteral("summer"));
    QVERIFY(m_tabs->remove(0));
    m_tabs->setCurrent(0);
    m_tabs->setCurrent(1);

    QCOMPARE(m_tabs->at(1).name, QStringLiteral("Shuffled"));
    QCOMPARE(m_library->searchText(), QStringLiteral("summer"));
}

// A search of one kind means nothing to the other, also once the tab is back to its kind.
void TestTabContent::dropsTheSearchOfATabOfAnotherKind()
{
    m_tabs->setCurrent(2);
    m_library->search(QStringLiteral("summer"));
    QVERIFY(m_tabs->setKind(2, LibraryTabs::Kind::Albums));
    const QString albumSearch = m_albums->searchText();
    QVERIFY(m_tabs->setKind(2, LibraryTabs::Kind::Media));

    QCOMPARE(albumSearch, QString());
    QCOMPARE(m_library->searchText(), QString());
}

void TestTabContent::startsANewTabWithoutASearch()
{
    m_library->search(QStringLiteral("summer"));
    const int added = m_tabs->addMediaTab(QStringLiteral("Recent"), {});
    m_tabs->setCurrent(added);
    const QString newSearch = m_library->searchText();
    m_tabs->setCurrent(0);

    QCOMPARE(newSearch, QString());
    QCOMPARE(m_library->searchText(), QStringLiteral("summer"));
}

void TestTabContent::keepsTheSearchOfAnEditedTab()
{
    m_library->search(QStringLiteral("summer"));
    m_tabs->setCurrent(2);
    QVERIFY(m_tabs->updateTab(0, QStringLiteral("Everything"), {}));
    m_tabs->setCurrent(0);

    QCOMPARE(m_library->searchText(), QStringLiteral("summer"));
}

// The media grid searched while an album tab is current
void TestTabContent::keepsNoSearchOfTheOtherGrid()
{
    m_tabs->setCurrent(1);
    m_library->search(QStringLiteral("summer"));
    m_tabs->setCurrent(0);
    const QString mediaSearch = m_library->searchText();
    m_tabs->setCurrent(1);

    QCOMPARE(mediaSearch, QString());
    QCOMPARE(m_albums->searchText(), QString());
}

void TestTabContent::groupsAsTheTabDoes()
{
    QVERIFY(m_tabs->update(2,
                           {QStringLiteral("Shuffled"),
                            LibraryTabs::Kind::Media,
                            {},
                            QStringLiteral("newest_first"),
                            QStringLiteral("month")}));
    const Library::Grouping first = m_library->grouping();

    m_tabs->setCurrent(2);

    QCOMPARE(first, Library::Grouping::None);
    QCOMPARE(m_library->grouping(), Library::Grouping::Month);
}

// A media group chosen while an album tab is current is no album tab's.
void TestTabContent::keepsAGroupChosenInTheSidebarWithTheTab()
{
    m_library->setGrouping(Library::Grouping::Year);
    m_tabs->setCurrent(1);
    m_library->setGrouping(Library::Grouping::Month);
    m_tabs->setCurrent(2);
    const Library::Grouping otherTabs = m_library->grouping();
    m_tabs->setCurrent(0);

    QCOMPARE(otherTabs, Library::Grouping::None);
    QCOMPARE(m_tabs->at(0).group, QStringLiteral("year"));
    QCOMPARE(m_tabs->at(1).group, QString());
    QCOMPARE(m_library->grouping(), Library::Grouping::Year);
    QCOMPARE(m_settings->libraryTabs()->at(0).group, QStringLiteral("year"));
}

// Each album tab its own; the media tabs keep theirs.
void TestTabContent::groupsTheAlbumsAsTheTabDoes()
{
    QVERIFY(m_tabs->add({QStringLiteral("Comics by year"),
                         LibraryTabs::Kind::Albums,
                         {},
                         QStringLiteral("newest_first"),
                         QStringLiteral("year")}));
    m_albums->setGrouping(Albums::Grouping::Year);  // while a media tab is current: no media tab's
    m_tabs->setCurrent(1);
    m_albums->setGrouping(Albums::Grouping::Category);
    m_tabs->setCurrent(3);
    const Albums::Grouping second = m_albums->grouping();
    m_tabs->setCurrent(1);

    QCOMPARE(second, Albums::Grouping::Year);
    QCOMPARE(m_albums->grouping(), Albums::Grouping::Category);
    QCOMPARE(m_tabs->at(1).group, QStringLiteral("category"));
    QCOMPARE(m_tabs->at(3).group, QStringLiteral("year"));
    QCOMPARE(m_tabs->at(0).group, QString());
    QCOMPARE(m_settings->libraryTabs()->at(1).group, QStringLiteral("category"));
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestTabContent)

#include "TestTabContent.moc"
