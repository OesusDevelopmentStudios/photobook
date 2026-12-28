/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

#include "Connection.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/FakeTokenStore.hpp"

namespace photobook::connection
{

namespace
{

using fakes::FakeServer;
using fakes::FakeTokenStore;
using fakes::Keyring;
using fakes::problem;
using fakes::response;
using server_client::HttpRequest;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString localUrl = serverUrl + QStringLiteral("/api/v1/server/local");

const QByteArray serverInfoJson =
    R"({"name":"photobook-db","version":"0.4.0","api_version":1,"setup_required":false,"video_support":true})";
// An admin has allowed this user to delete.
const QByteArray loginJson = R"({"id":3,"token":"pk_new",
    "user":{"id":2,"username":"restrictedUser","role":"user","may_delete_media":true}})";
const QByteArray currentUserJson = R"({"id":2,"username":"restrictedUser","role":"user","may_delete_media":true})";
const QByteArray devicesJson = R"({"items":[{"id":3,"device_name":"laptop","created_at":"2026-11-15T19:22:03Z",
    "last_used_at":"2026-11-15T19:22:04Z","expires_at":null,"is_current":true}]})";

}  // namespace

class TestConnection : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void findsTheServer();
    void triesPlainHttpWhenHttpsDoesNotAnswer();
    void asksForAnAddress();
    void refusesWhatIsNotAPhotobookServer();
    void pointsToTheSetupPageOfANewServer();
    void checksTheServersVersion_data();
    void checksTheServersVersion();
    void knowsWhetherTheServerTakesVideos();
    void passesOnTheServersUpdate();
    void linksToTheWebAdmin_data();
    void linksToTheWebAdmin();

    void logsInAndKeepsTheLogin();
    void staysOnTheLoginAfterAWrongPassword();
    void logsInWithoutAKeyring();

    void startsWithoutServerIfNoneIsRemembered();
    void restoresTheLoginAtStart();
    void asksTheServerAlsoWithoutAKeptLogin();
    void refusesATooOldServerAlsoWithoutAKeptLogin();
    void ignoresARestoredLoginAfterAServerChange();
    void asksToLogInAgainWhenTheLoginHasEnded();
    void staysOfflineWhenTheServerDoesNotAnswer();
    void keepsTheLoginWhileTheServerIsTooOld();

    void logsOutAndEndsThisDevicesLogin();
    void givesTheClientOnlyWhileLoggedIn();

    void learnsWhereTheLibraryIsWhenTheServerRunsHere();
    void learnsItWhenTheLoginIsRestored();
    void knowsNoFolderOfAServerElsewhere();
    void doesNotAskWithoutAMachineId();
    void forgetsTheFolderOnLogout();

private:
    // machineId: this computer's app-specific ID; empty: none known
    std::unique_ptr<Connection> createConnection(const QString& machineId = {});
    void logInAsrestrictedUser(Connection& connection);

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::shared_ptr<Keyring> m_keyring;
};

void TestConnection::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_server = std::make_shared<FakeServer>();
    m_server->answer("GET", serverUrl + QStringLiteral("/api/v1/server/info"), response(200, serverInfoJson));
    m_server->answer("POST", serverUrl + QStringLiteral("/api/v1/auth/tokens"), response(201, loginJson));
    m_server->answer("GET", serverUrl + QStringLiteral("/api/v1/auth/me"), response(200, currentUserJson));
    m_server->answer("GET", serverUrl + QStringLiteral("/api/v1/auth/tokens"), response(200, devicesJson));
    m_server->answer("DELETE", serverUrl + QStringLiteral("/api/v1/auth/tokens/3"), response(204, {}));
    m_keyring = std::make_shared<Keyring>();
}

std::unique_ptr<Connection> TestConnection::createConnection(const QString& machineId)
{
    auto serverClientFactory = [server = m_server](const QUrl& url) {
        return std::make_unique<server_client::ServerClient>(url, server);
    };
    return std::make_unique<Connection>(
        serverClientFactory, std::make_unique<FakeTokenStore>(m_keyring), m_settings.get(), machineId);
}

void TestConnection::logInAsrestrictedUser(Connection& connection)
{
    connection.checkServer(serverUrl);
    QTRY_COMPARE(connection.state(), Connection::State::ServerFound);
    connection.logIn(QStringLiteral("restrictedUser"), QStringLiteral("correct horse"));
    QTRY_COMPARE(connection.state(), Connection::State::LoggedIn);
}

void TestConnection::findsTheServer()
{
    const auto connection = createConnection();
    QList<Connection::State> states;
    connect(connection.get(), &Connection::stateChanged, this, [&states, &connection]() {
        states.append(connection->state());
    });

    connection->checkServer(QStringLiteral(" https://photos.example.org "));

    QTRY_COMPARE(connection->state(), Connection::State::ServerFound);
    QCOMPARE(states, QList<Connection::State>({Connection::State::CheckingServer, Connection::State::ServerFound}));
    QCOMPARE(connection->serverAddress(), serverUrl);
    QCOMPARE(connection->serverDescription(), QStringLiteral("photobook-db 0.4.0"));
    QVERIFY(!connection->isPlainHttp());
    QVERIFY(connection->hasVideoSupport());
    QVERIFY(connection->errorMessage().isEmpty());
}

// A server without FFmpeg
void TestConnection::knowsWhetherTheServerTakesVideos()
{
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/server/info"),
                     response(200,
                              R"({"name":"photobook-db","version":"0.4.0","api_version":1,"setup_required":false,
                                  "video_support":false})"));
    const auto connection = createConnection();

    connection->checkServer(serverUrl);

    QTRY_COMPARE(connection->state(), Connection::State::ServerFound);
    QVERIFY(!connection->hasVideoSupport());
}

void TestConnection::passesOnTheServersUpdate()
{
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/server/info"),
                     response(200,
                              R"({"name":"photobook-db","version":"0.4.0","api_version":1,"setup_required":false,
                                  "video_support":true,"update":{"version":"0.4.1","same_line":true,
                                  "url":"https://github.com/example/releases/tag/v0.4.1"}})"));
    const auto connection = createConnection();
    QVERIFY(connection->serverUpdateVersion().isEmpty());

    connection->checkServer(serverUrl);

    QTRY_COMPARE(connection->serverUpdateVersion(), QStringLiteral("0.4.1"));
    QVERIFY(connection->serverUpdateSameLine());
    QCOMPARE(connection->serverUpdatePageUrl(), QUrl(serverUrl + QStringLiteral("/admin/settings?section=updates")));
}

void TestConnection::triesPlainHttpWhenHttpsDoesNotAnswer()
{
    m_server->unreachableOrigins.insert(QStringLiteral("https://raspberrypi.local:8737"));
    m_server->answer(
        "GET", QStringLiteral("http://raspberrypi.local:8737/api/v1/server/info"), response(200, serverInfoJson));
    const auto connection = createConnection();

    connection->checkServer(QStringLiteral("raspberrypi.local:8737"));

    QTRY_COMPARE(connection->state(), Connection::State::ServerFound);
    QCOMPARE(connection->serverAddress(), QStringLiteral("http://raspberrypi.local:8737"));
    QVERIFY(connection->isPlainHttp());  // the page warns about it
}

void TestConnection::asksForAnAddress()
{
    const auto connection = createConnection();

    connection->checkServer(QStringLiteral("  "));

    QCOMPARE(connection->state(), Connection::State::NoServer);
    QVERIFY(connection->errorMessage().contains(QStringLiteral("Enter the server's address")));
    QVERIFY(m_server->requests.isEmpty());
}

void TestConnection::refusesWhatIsNotAPhotobookServer()
{
    m_server->answer(
        "GET", QStringLiteral("https://example.org/api/v1/server/info"), response(404, "<html>Not Found</html>"));
    const auto connection = createConnection();

    connection->checkServer(QStringLiteral("https://example.org"));

    QTRY_COMPARE(connection->state(), Connection::State::NoServer);
    QVERIFY(connection->errorMessage().contains(QStringLiteral("is not a photobook-db server")));
}

void TestConnection::pointsToTheSetupPageOfANewServer()
{
    m_server->answer(
        "GET",
        serverUrl + QStringLiteral("/api/v1/server/info"),
        response(200, R"({"name":"photobook-db","version":"0.4.0","api_version":1,"setup_required":true})"));
    const auto connection = createConnection();

    connection->checkServer(serverUrl);

    QTRY_COMPARE(connection->state(), Connection::State::NoServer);
    QVERIFY(connection->errorMessage().contains(QStringLiteral("https://photos.example.org/admin/setup")));
}

void TestConnection::checksTheServersVersion_data()
{
    QTest::addColumn<QString>("version");
    QTest::addColumn<Connection::State>("expectedState");
    QTest::addColumn<QStringList>("expectedMessageParts");

    QTest::newRow("refusesAServerOfAnOlderLine")
        << QStringLiteral("0.3.0") << Connection::State::NoServer
        << QStringList{QStringLiteral("too old (photobook-db 0.3.0)"), QStringLiteral("photobook-db 0.4.x")};
    // Before 1.0 each 0.x line may change the API: a server of the next line is refused too.
    QTest::newRow("refusesAServerOfANewerLine")
        << QStringLiteral("0.5.0") << Connection::State::NoServer
        << QStringList{QStringLiteral("newer (photobook-db 0.5.0)"), QStringLiteral("Update Photobook")};
    QTest::newRow("acceptsALaterReleaseOfItsLine")
        << QStringLiteral("0.4.7") << Connection::State::ServerFound << QStringList();
    // A development build of the server, e.g. 0.4.0.dev0, has the 0.4.0 features.
    QTest::newRow("acceptsAPreReleaseOfItsLine")
        << QStringLiteral("0.4.0.dev0") << Connection::State::ServerFound << QStringList();
}

void TestConnection::checksTheServersVersion()
{
    QFETCH(QString, version);
    QFETCH(Connection::State, expectedState);
    QFETCH(QStringList, expectedMessageParts);
    const QJsonObject info{{QStringLiteral("name"), QStringLiteral("photobook-db")},
                           {QStringLiteral("version"), version},
                           {QStringLiteral("api_version"), 1},
                           {QStringLiteral("setup_required"), false}};
    m_server->answer(
        "GET", serverUrl + QStringLiteral("/api/v1/server/info"), response(200, QJsonDocument(info).toJson()));
    const auto connection = createConnection();

    connection->checkServer(serverUrl);

    QTRY_COMPARE(connection->state(), expectedState);
    for (const QString& part : expectedMessageParts)
    {
        QVERIFY2(connection->errorMessage().contains(part), qPrintable(connection->errorMessage()));
    }
}

void TestConnection::linksToTheWebAdmin_data()
{
    QTest::addColumn<QString>("serverRoot");
    QTest::addColumn<QString>("typedAddress");
    QTest::addColumn<QUrl>("expectedUrl");

    QTest::newRow("linksToTheWebAdmin") << serverUrl << serverUrl
                                        << QUrl(QStringLiteral("https://photos.example.org/admin/login"));
    // Behind a reverse proxy the server may live under a path of its own.
    const QString proxiedUrl = QStringLiteral("https://example.org/photobook");
    QTest::newRow("linksToTheWebAdminUnderTheServersPath")
        << proxiedUrl << proxiedUrl + QLatin1Char('/')
        << QUrl(QStringLiteral("https://example.org/photobook/admin/login"));
}

void TestConnection::linksToTheWebAdmin()
{
    QFETCH(QString, serverRoot);
    QFETCH(QString, typedAddress);
    QFETCH(QUrl, expectedUrl);
    m_server->answer("GET", serverRoot + QStringLiteral("/api/v1/server/info"), response(200, serverInfoJson));
    const auto connection = createConnection();
    QVERIFY(connection->webAdminUrl().isEmpty());  // no server yet

    connection->checkServer(typedAddress);

    QTRY_COMPARE(connection->state(), Connection::State::ServerFound);
    QCOMPARE(connection->webAdminUrl(), expectedUrl);
}

void TestConnection::logsInAndKeepsTheLogin()
{
    const auto connection = createConnection();

    logInAsrestrictedUser(*connection);

    QCOMPARE(connection->username(), QStringLiteral("restrictedUser"));
    QVERIFY(connection->mayDeleteMedia());  // from the login answer
    QCOMPARE(m_keyring->tokens.value(serverUrl), QStringLiteral("pk_new"));
    QCOMPARE(connection->token(), QStringLiteral("pk_new"));
    QCOMPARE(m_settings->serverUrl(), QUrl(serverUrl));
    QCOMPARE(m_settings->serverUsername(), QStringLiteral("restrictedUser"));
    QVERIFY(connection->keyringWarning().isEmpty());
}

void TestConnection::staysOnTheLoginAfterAWrongPassword()
{
    m_server->answer("POST", serverUrl + QStringLiteral("/api/v1/auth/tokens"), problem(401, "not_authenticated"));
    const auto connection = createConnection();
    connection->checkServer(serverUrl);
    QTRY_COMPARE(connection->state(), Connection::State::ServerFound);

    connection->logIn(QStringLiteral("restrictedUser"), QStringLiteral("wrong"));

    QTRY_COMPARE(connection->errorMessage(), QStringLiteral("Wrong username or password."));
    QCOMPARE(connection->state(), Connection::State::ServerFound);
    QVERIFY(m_keyring->tokens.isEmpty());
}

void TestConnection::logsInWithoutAKeyring()
{
    m_keyring->available = false;
    const auto connection = createConnection();

    logInAsrestrictedUser(*connection);

    QTRY_VERIFY(connection->keyringWarning().contains(QStringLiteral("log in again")));
    QCOMPARE(connection->state(), Connection::State::LoggedIn);  // until the app ends
}

void TestConnection::startsWithoutServerIfNoneIsRemembered()
{
    const auto connection = createConnection();

    connection->restoreLogin();

    QCOMPARE(connection->state(), Connection::State::NoServer);
}

// The answers of a restore still on their way when the user changes the server must not log in after all.
void TestConnection::ignoresARestoredLoginAfterAServerChange()
{
    m_settings->setServerUrl(QUrl(serverUrl));
    m_settings->setServerUsername(QStringLiteral("restrictedUser"));
    m_keyring->tokens.insert(serverUrl, QStringLiteral("pk_kept"));
    m_server->holdAnswers = true;
    const auto connection = createConnection();
    connection->restoreLogin();
    QTRY_COMPARE(m_server->requests.size(), 1);  // the server's info

    connection->changeServer();
    m_server->releaseAnswers();
    QTest::qWait(50);
    m_server->releaseAnswers();  // and the user's, if it was asked
    QTest::qWait(50);

    QCOMPARE(connection->state(), Connection::State::NoServer);
}

void TestConnection::restoresTheLoginAtStart()
{
    m_settings->setServerUrl(QUrl(serverUrl));
    m_settings->setServerUsername(QStringLiteral("restrictedUser"));
    m_keyring->tokens.insert(serverUrl, QStringLiteral("pk_kept"));
    const auto connection = createConnection();

    connection->restoreLogin();

    QTRY_COMPARE(connection->state(), Connection::State::LoggedIn);
    QVERIFY(connection->mayDeleteMedia());
    QCOMPARE(connection->serverDescription(), QStringLiteral("photobook-db 0.4.0"));
    QVERIFY(connection->hasVideoSupport());
    QVERIFY(m_server->requestsTo("POST", serverUrl + QStringLiteral("/api/v1/auth/tokens")).isEmpty());  // no password
    const QList<HttpRequest> meRequests = m_server->requestsTo("GET", serverUrl + QStringLiteral("/api/v1/auth/me"));
    QCOMPARE(fakes::authorizationOf(meRequests.last()), QByteArray("Bearer pk_kept"));
}

// E.g. after logging out and starting again: the login page, and the server's features already known for it
void TestConnection::asksTheServerAlsoWithoutAKeptLogin()
{
    m_settings->setServerUrl(QUrl(serverUrl));
    const auto connection = createConnection();

    connection->restoreLogin();

    QTRY_COMPARE(connection->state(), Connection::State::ServerFound);
    QCOMPARE(connection->serverDescription(), QStringLiteral("photobook-db 0.4.0"));
    QVERIFY(connection->hasVideoSupport());
}

void TestConnection::refusesATooOldServerAlsoWithoutAKeptLogin()
{
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server->answer(
        "GET",
        serverUrl + QStringLiteral("/api/v1/server/info"),
        response(200, R"({"name":"photobook-db","version":"0.3.0","api_version":1,"setup_required":false})"));
    const auto connection = createConnection();

    connection->restoreLogin();

    QTRY_COMPARE(connection->state(), Connection::State::ServerUnusable);
    QVERIFY(connection->errorMessage().contains(QStringLiteral("too old")));
}

void TestConnection::asksToLogInAgainWhenTheLoginHasEnded()
{
    m_settings->setServerUrl(QUrl(serverUrl));
    m_settings->setServerUsername(QStringLiteral("restrictedUser"));
    m_keyring->tokens.insert(serverUrl, QStringLiteral("pk_revoked"));
    m_server->answer("GET", serverUrl + QStringLiteral("/api/v1/auth/me"), problem(401, "not_authenticated"));
    const auto connection = createConnection();

    connection->restoreLogin();

    QTRY_COMPARE(connection->state(), Connection::State::ServerFound);
    QCOMPARE(connection->errorMessage(), QStringLiteral("Your login has ended. Log in again."));
    QCOMPARE(connection->username(), QStringLiteral("restrictedUser"));  // filled in for the next login
    QVERIFY(m_keyring->tokens.isEmpty());
}

void TestConnection::staysOfflineWhenTheServerDoesNotAnswer()
{
    m_settings->setServerUrl(QUrl(serverUrl));
    m_keyring->tokens.insert(serverUrl, QStringLiteral("pk_kept"));
    m_server->unreachableOrigins.insert(serverUrl);
    const auto connection = createConnection();

    connection->restoreLogin();

    QTRY_COMPARE(connection->state(), Connection::State::Offline);
    QVERIFY(connection->errorMessage().contains(QStringLiteral("Connection refused")));
    QCOMPARE(m_keyring->tokens.value(serverUrl), QStringLiteral("pk_kept"));  // for when it answers again
}

// E.g. the app was updated before the server. Once the server is updated, trying again logs in at once.
void TestConnection::keepsTheLoginWhileTheServerIsTooOld()
{
    m_settings->setServerUrl(QUrl(serverUrl));
    m_keyring->tokens.insert(serverUrl, QStringLiteral("pk_kept"));
    const QString infoUrl = serverUrl + QStringLiteral("/api/v1/server/info");
    m_server->answer(
        "GET",
        infoUrl,
        response(200, R"({"name":"photobook-db","version":"0.3.0","api_version":1,"setup_required":false})"));
    const auto connection = createConnection();

    connection->restoreLogin();

    QTRY_COMPARE(connection->state(), Connection::State::ServerUnusable);
    QVERIFY(connection->errorMessage().contains(QStringLiteral("too old")));
    QCOMPARE(m_keyring->tokens.value(serverUrl), QStringLiteral("pk_kept"));
    QVERIFY(m_server->requestsTo("GET", serverUrl + QStringLiteral("/api/v1/auth/me")).isEmpty());

    m_server->answer("GET", infoUrl, response(200, serverInfoJson));  // updated
    connection->restoreLogin();

    QTRY_COMPARE(connection->state(), Connection::State::LoggedIn);
}

void TestConnection::logsOutAndEndsThisDevicesLogin()
{
    const auto connection = createConnection();
    logInAsrestrictedUser(*connection);

    connection->logOut();

    QCOMPARE(connection->state(), Connection::State::ServerFound);
    QVERIFY(m_keyring->tokens.isEmpty());
    QVERIFY(!connection->mayDeleteMedia());
    QVERIFY(connection->token().isEmpty());
    const QString revokeUrl = serverUrl + QStringLiteral("/api/v1/auth/tokens/3");
    QTRY_COMPARE(m_server->requestsTo("DELETE", revokeUrl).size(), 1);
    QCOMPARE(fakes::authorizationOf(m_server->requestsTo("DELETE", revokeUrl).first()), QByteArray("Bearer pk_new"));
}

void TestConnection::givesTheClientOnlyWhileLoggedIn()
{
    const auto connection = createConnection();
    QList<Connection::State> statesWithClient;
    connect(connection.get(), &Connection::stateChanged, this, [&statesWithClient, &connection]() {
        if (connection->loggedInClient() != nullptr)
        {
            statesWithClient.append(connection->state());
        }
    });
    QVERIFY(connection->loggedInClient() == nullptr);

    logInAsrestrictedUser(*connection);
    QVERIFY(connection->loggedInClient() != nullptr);
    connection->logOut();

    QVERIFY(connection->loggedInClient() == nullptr);
    QCOMPARE(statesWithClient, QList<Connection::State>{Connection::State::LoggedIn});
}

void TestConnection::learnsWhereTheLibraryIsWhenTheServerRunsHere()
{
    m_server->answer(
        "GET", localUrl, response(200, R"({"library_dir":"/home/restrictedUser/Pictures/photobook-library"})"));
    const auto connection = createConnection(QStringLiteral("9d623a36"));
    QSignalSpy changed(connection.get(), &Connection::localLibraryDirChanged);

    logInAsrestrictedUser(*connection);

    QTRY_COMPARE(connection->localLibraryDir(), QStringLiteral("/home/restrictedUser/Pictures/photobook-library"));
    QCOMPARE(changed.size(), 1);
    const QUrl asked = m_server->requestsTo("GET", localUrl).first().url;
    QCOMPARE(QUrlQuery(asked).queryItemValue(QStringLiteral("machine")), QStringLiteral("9d623a36"));
}

void TestConnection::learnsItWhenTheLoginIsRestored()
{
    m_server->answer(
        "GET", localUrl, response(200, R"({"library_dir":"/home/restrictedUser/Pictures/photobook-library"})"));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_keyring->tokens.insert(serverUrl, QStringLiteral("pk_kept"));
    const auto connection = createConnection(QStringLiteral("9d623a36"));

    connection->restoreLogin();

    QTRY_COMPARE(connection->localLibraryDir(), QStringLiteral("/home/restrictedUser/Pictures/photobook-library"));
}

void TestConnection::knowsNoFolderOfAServerElsewhere()
{
    m_server->answer("GET", localUrl, problem(404, "not_same_machine"));
    const auto connection = createConnection(QStringLiteral("9d623a36"));

    logInAsrestrictedUser(*connection);

    QTRY_COMPARE(m_server->requestsTo("GET", localUrl).size(), 1);
    QTest::qWait(50);  // the answer arrives after the request
    QVERIFY(connection->localLibraryDir().isEmpty());
    QCOMPARE(connection->state(), Connection::State::LoggedIn);
}

void TestConnection::doesNotAskWithoutAMachineId()
{
    const auto connection = createConnection();

    logInAsrestrictedUser(*connection);

    QTest::qWait(50);
    QVERIFY(m_server->requestsTo("GET", localUrl).isEmpty());
    QVERIFY(connection->localLibraryDir().isEmpty());
}

void TestConnection::forgetsTheFolderOnLogout()
{
    m_server->answer(
        "GET", localUrl, response(200, R"({"library_dir":"/home/restrictedUser/Pictures/photobook-library"})"));
    const auto connection = createConnection(QStringLiteral("9d623a36"));
    logInAsrestrictedUser(*connection);
    QTRY_VERIFY(!connection->localLibraryDir().isEmpty());

    connection->logOut();

    QVERIFY(connection->localLibraryDir().isEmpty());
}

}  // namespace photobook::connection

QTEST_GUILESS_MAIN(photobook::connection::TestConnection)
#include "TestConnection.moc"
