/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QJsonArray>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "Connection.hpp"
#include "HiddenFilterCarryOver.hpp"
#include "LibraryTabs.hpp"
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

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString preferencesUrl = serverUrl + QStringLiteral("/api/v1/preferences");

server_client::HttpResponse hiddenFilters(const QStringList& filters)
{
    return fakes::jsonResponse(200, {{QStringLiteral("hidden_filters"), QJsonArray::fromStringList(filters)}});
}

}  // namespace

// The tabs: Albums, Library (its query "category:photo"), Portraits. Not logged in until a test logs in.
class TestHiddenFilterCarryOver : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void addsEachFilterToTheFirstMediaTab();
    void waitsForTheLogin();
    void asksNothingOnceLoggedOut();
    void carriesOverOnlyOnce();
    void addsNoTermTheTabHasAlready();
    void hasNothingToCarryOverWithoutFilters();
    void asksAgainAtTheNextLoginAfterAFailure();
    void findsNoneOnAServerWithoutThem();

private:
    QString query(int row) const;
    void start();
    void restart();  // logged in again, with the same settings and tabs

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<LibraryTabs> m_tabs;
    std::unique_ptr<HiddenFilterCarryOver> m_carryOver;
    std::unique_ptr<QSignalSpy> m_carriedOver;
};

void TestHiddenFilterCarryOver::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

void TestHiddenFilterCarryOver::init()
{
    m_carriedOver.reset();
    m_carryOver.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    m_server->answer("GET", preferencesUrl, hiddenFilters({QStringLiteral("rating:private")}));
    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    m_tabs = std::make_unique<LibraryTabs>(m_settings.get());
    m_tabs->startMove(1);  // Albums first
    m_tabs->previewMove(0);
    m_tabs->finishMove();
    m_tabs->update(1, {QStringLiteral("Library"), LibraryTabs::Kind::Media, QStringLiteral("category:photo")});
    m_tabs->add({QStringLiteral("Portraits"), LibraryTabs::Kind::Media, {}});
}

QString TestHiddenFilterCarryOver::query(int row) const
{
    return m_tabs->at(row).query;
}

void TestHiddenFilterCarryOver::start()
{
    m_carryOver = std::make_unique<HiddenFilterCarryOver>(m_connection.get(), m_tabs.get(), m_settings.get());
    m_carriedOver = std::make_unique<QSignalSpy>(m_carryOver.get(), &HiddenFilterCarryOver::carriedOver);
}

void TestHiddenFilterCarryOver::restart()
{
    m_carriedOver.reset();
    m_carryOver.reset();
    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    start();
    fakes::logIn(*m_connection);
}

// Each as "-filter", after what the tab has; the others stay as they are
void TestHiddenFilterCarryOver::addsEachFilterToTheFirstMediaTab()
{
    m_server->answer("GET",
                     preferencesUrl,
                     hiddenFilters({QStringLiteral("rating:private"), QStringLiteral("category:refs|meta:wip")}));
    fakes::logIn(*m_connection);

    start();

    QTRY_COMPARE(query(1), QStringLiteral("category:photo -rating:private -category:refs|meta:wip"));
    QCOMPARE(query(2), QString());
    QCOMPARE(m_carriedOver->size(), 1);
    QCOMPARE(m_carriedOver->first().first().toString(), QStringLiteral("Library"));
    QVERIFY(m_settings->hiddenFiltersCarriedOver());
}

void TestHiddenFilterCarryOver::waitsForTheLogin()
{
    start();
    QTest::qWait(20);
    QCOMPARE(m_server->requestsTo("GET", preferencesUrl).size(), 0);

    fakes::logIn(*m_connection);

    QTRY_COMPARE(query(1), QStringLiteral("category:photo -rating:private"));
}

// The connection keeps its server after a log out
void TestHiddenFilterCarryOver::asksNothingOnceLoggedOut()
{
    fakes::logIn(*m_connection);
    m_connection->logOut();

    start();
    QTest::qWait(20);

    QCOMPARE(m_server->requestsTo("GET", preferencesUrl).size(), 0);
}

// Taken out of the tab again, a filter stays out after a restart; the server's filters are not asked for again.
void TestHiddenFilterCarryOver::carriesOverOnlyOnce()
{
    fakes::logIn(*m_connection);
    start();
    QTRY_VERIFY(m_settings->hiddenFiltersCarriedOver());
    m_tabs->update(1, {QStringLiteral("Library"), LibraryTabs::Kind::Media, {}});

    restart();
    QTest::qWait(20);

    QCOMPARE(query(1), QString());
    QCOMPARE(m_server->requestsTo("GET", preferencesUrl).size(), 1);
}

void TestHiddenFilterCarryOver::addsNoTermTheTabHasAlready()
{
    m_tabs->update(1, {QStringLiteral("Library"), LibraryTabs::Kind::Media, QStringLiteral("-rating:private")});
    fakes::logIn(*m_connection);

    start();

    QTRY_VERIFY(m_settings->hiddenFiltersCarriedOver());
    QCOMPARE(query(1), QStringLiteral("-rating:private"));
    QCOMPARE(m_carriedOver->size(), 0);
}

void TestHiddenFilterCarryOver::hasNothingToCarryOverWithoutFilters()
{
    m_server->answer("GET", preferencesUrl, hiddenFilters({}));
    fakes::logIn(*m_connection);

    start();

    QTRY_VERIFY(m_settings->hiddenFiltersCarriedOver());
    QCOMPARE(query(1), QStringLiteral("category:photo"));
    QCOMPARE(m_carriedOver->size(), 0);
}

// The server could not answer: asked again at the next start
void TestHiddenFilterCarryOver::asksAgainAtTheNextLoginAfterAFailure()
{
    m_server->answer("GET", preferencesUrl, fakes::response(500, {}));
    fakes::logIn(*m_connection);
    start();
    QTRY_COMPARE(m_server->requestsTo("GET", preferencesUrl).size(), 1);
    QTest::qWait(20);
    QVERIFY(!m_settings->hiddenFiltersCarriedOver());
    QCOMPARE(query(1), QStringLiteral("category:photo"));

    m_server->answer("GET", preferencesUrl, hiddenFilters({QStringLiteral("rating:private")}));
    restart();

    QTRY_COMPARE(query(1), QStringLiteral("category:photo -rating:private"));
    QVERIFY(m_settings->hiddenFiltersCarriedOver());
}

// A later server, without hidden filters at all
void TestHiddenFilterCarryOver::findsNoneOnAServerWithoutThem()
{
    m_server->answer("GET", preferencesUrl, fakes::response(404, {}));
    fakes::logIn(*m_connection);

    start();

    QTRY_VERIFY(m_settings->hiddenFiltersCarriedOver());
    QCOMPARE(query(1), QStringLiteral("category:photo"));
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestHiddenFilterCarryOver)

#include "TestHiddenFilterCarryOver.moc"
