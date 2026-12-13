/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "Connection.hpp"
#include "Settings.hpp"
#include "TabQueryCheck.hpp"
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

// The server refuses a query naming the namespace "weather", which it does not have; any other finds 7.
server_client::HttpResponse searchAnswer(const HttpRequest& request)
{
    if (fakes::queryValue(request, QStringLiteral("q")).contains(QStringLiteral("weather:")))
    {
        return fakes::jsonResponse(400,
                                   {{QStringLiteral("type"), QStringLiteral("t")},
                                    {QStringLiteral("title"), QStringLiteral("Invalid search")},
                                    {QStringLiteral("status"), 400},
                                    {QStringLiteral("code"), QStringLiteral("invalid_query")},
                                    {QStringLiteral("detail"), QStringLiteral("There is no namespace weather.")}});
    }

    return fakes::mediaPageJson({1}, QStringLiteral("more"), 7);
}

}  // namespace

class TestTabQueryCheck : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void countsWhatAQueryFinds();
    void saysWhyTheServerRefusesIt();
    void ignoresTheAnswerToAnOlderQuery();
    void forgetsWhatItKnewWhenCleared();
    void needsAServer();

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<TabQueryCheck> m_check;
};

void TestTabQueryCheck::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

// Logged in, as in the settings
void TestTabQueryCheck::init()
{
    m_check.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    m_server->answerWith("GET", mediaUrl, searchAnswer);
    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_check = std::make_unique<TabQueryCheck>(m_connection.get());
}

// As the library would search inside the tab: everything, also what the server's hidden filters hide
void TestTabQueryCheck::countsWhatAQueryFinds()
{
    QSignalSpy accepted(m_check.get(), &TabQueryCheck::accepted);
    m_server->holdAnswers = true;

    m_check->check(QStringLiteral(" character:* -rating:private "));
    QTRY_COMPARE(m_server->requestsTo("GET", mediaUrl).size(), 1);
    QVERIFY(m_check->isChecking());
    m_server->releaseAnswers();

    QTRY_COMPARE(m_check->mediaCount(), 7);
    QVERIFY(!m_check->isChecking());
    QVERIFY(m_check->errorMessage().isEmpty());
    QCOMPARE(accepted.size(), 1);
    QCOMPARE(accepted.first().first().toString(), QStringLiteral("character:* -rating:private"));
    const HttpRequest request = m_server->requestsTo("GET", mediaUrl).last();
    QCOMPARE(fakes::queryValue(request, QStringLiteral("q")), QStringLiteral("character:* -rating:private"));
    QCOMPARE(fakes::queryValue(request, QStringLiteral("limit")), QStringLiteral("1"));
    QCOMPARE(fakes::queryValue(request, QStringLiteral("include_hidden")), QStringLiteral("true"));
}

void TestTabQueryCheck::saysWhyTheServerRefusesIt()
{
    QSignalSpy accepted(m_check.get(), &TabQueryCheck::accepted);

    m_check->check(QStringLiteral("weather:sunny"));

    QTRY_COMPARE(m_check->errorMessage(), QStringLiteral("Invalid search. There is no namespace weather."));
    QCOMPARE(m_check->mediaCount(), -1);
    QVERIFY(!m_check->isChecking());
    QCOMPARE(accepted.size(), 0);
}

// Typed on: only the last query's answer counts.
void TestTabQueryCheck::ignoresTheAnswerToAnOlderQuery()
{
    QSignalSpy accepted(m_check.get(), &TabQueryCheck::accepted);
    m_server->holdAnswers = true;
    m_check->check(QStringLiteral("summer"));
    m_check->check(QStringLiteral("weather:sunny"));
    QTRY_COMPARE(m_server->requestsTo("GET", mediaUrl).size(), 2);

    m_server->releaseAnswer(1);  // the newer first…
    m_server->releaseAnswers();  // …the older after it

    QTRY_VERIFY(!m_check->errorMessage().isEmpty());
    QTest::qWait(20);
    QCOMPARE(accepted.size(), 0);
    QCOMPARE(m_check->mediaCount(), -1);
}

void TestTabQueryCheck::forgetsWhatItKnewWhenCleared()
{
    m_check->check(QStringLiteral("summer"));
    QTRY_COMPARE(m_check->mediaCount(), 7);
    QSignalSpy accepted(m_check.get(), &TabQueryCheck::accepted);
    m_server->holdAnswers = true;

    m_check->check(QStringLiteral("winter"));
    QTRY_COMPARE(m_server->requestsTo("GET", mediaUrl).size(), 2);
    m_check->clear();
    m_server->releaseAnswers();
    QTest::qWait(20);

    QCOMPARE(m_check->mediaCount(), -1);
    QVERIFY(!m_check->isChecking());
    QCOMPARE(accepted.size(), 0);  // the answer for winter came after
}

void TestTabQueryCheck::needsAServer()
{
    m_connection->logOut();

    m_check->check(QStringLiteral("summer"));

    QVERIFY(!m_check->errorMessage().isEmpty());
    QVERIFY(!m_check->isChecking());
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestTabQueryCheck)

#include "TestTabQueryCheck.moc"
