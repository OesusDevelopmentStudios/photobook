/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

#include "BulkTagEditor.hpp"
#include "Connection.hpp"
#include "Namespaces.hpp"
#include "SearchSuggestions.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "TagEditor.hpp"
#include "UploadTagEditor.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"
#include "fakes/TagRows.hpp"

namespace photobook::tag_editor
{

using connection::Connection;
using fakes::FakeServer;
using fakes::namespaceJson;
using fakes::rowOf;

namespace
{

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString namespacesUrl = serverUrl + QStringLiteral("/api/v1/namespaces");
const QString tagsUrl = serverUrl + QStringLiteral("/api/v1/tags");

QJsonArray builtinNamespaces()
{
    return {namespaceJson(QStringLiteral("category"), true), namespaceJson(QStringLiteral("general"), false)};
}

}  // namespace

// The list that the tag editors and the search fields share
class TestNamespaces : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void isReadOncePerLoginForAll();
    void isReadWhenAlreadyLoggedIn();
    void isReadAgainWhereEditingStarts();
    void readingItAgainReachesEveryEditor();
    void keepsTheKnownValuesWhileReading();
    void keepsTheKnownValuesWithoutAnAnswer();
    void dropsAnAnswerToAnEarlierReading();
    void forgetsThePreviousUsersValues();
    void readsTheAlbumsOwnNamespaces();

private:
    void answerNamespaces(const QJsonArray& items);
    void answerCategories(const QStringList& names);

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Namespaces> m_namespaces;
};

void TestNamespaces::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

// Not logged in yet
void TestNamespaces::init()
{
    m_namespaces.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    answerNamespaces(builtinNamespaces());
    answerCategories({QStringLiteral("photo"), QStringLiteral("artwork")});
    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    m_namespaces = std::make_unique<Namespaces>(m_connection.get());
}

void TestNamespaces::answerNamespaces(const QJsonArray& items)
{
    m_server->answer("GET", namespacesUrl, fakes::jsonResponse(200, {{QStringLiteral("items"), items}}));
}

void TestNamespaces::answerCategories(const QStringList& names)
{
    QJsonArray items;
    for (const QString& name : names)
    {
        items.append(QJsonObject{{QStringLiteral("tag"), QString(QStringLiteral("category:") + name)},
                                 {QStringLiteral("media_count"), 1}});
    }

    m_server->answer("GET", tagsUrl, fakes::jsonResponse(200, {{QStringLiteral("items"), items}}));
}

void TestNamespaces::isReadOncePerLoginForAll()
{
    const TagEditor tagEditor(m_connection.get(), m_namespaces.get());
    const BulkTagEditor bulkTagEditor(m_connection.get(), m_namespaces.get());
    const UploadTagEditor uploadTagEditor(m_connection.get(), m_namespaces.get());
    const SearchSuggestions searchSuggestions(m_connection.get(), m_namespaces.get());
    QVERIFY(m_server->requestsTo("GET", namespacesUrl).isEmpty());

    fakes::logIn(*m_connection);

    QTRY_COMPARE(m_namespaces->knownValues(QStringLiteral("category")).size(), 2);
    QCOMPARE(m_server->requestsTo("GET", namespacesUrl).size(), 1);
    QCOMPARE(m_server->requestsTo("GET", tagsUrl).size(), 1);
}

void TestNamespaces::isReadWhenAlreadyLoggedIn()
{
    fakes::logIn(*m_connection);

    const Namespaces namespaces(m_connection.get());

    QTRY_COMPARE(namespaces.knownValues(QStringLiteral("category")).size(), 2);
}

// Namespaces may have been added on the server since.
void TestNamespaces::isReadAgainWhereEditingStarts()
{
    TagEditor tagEditor(m_connection.get(), m_namespaces.get());
    BulkTagEditor bulkTagEditor(m_connection.get(), m_namespaces.get());
    UploadTagEditor uploadTagEditor(m_connection.get(), m_namespaces.get());
    fakes::logIn(*m_connection);
    const auto timesRead = [this]() { return m_server->requestsTo("GET", namespacesUrl).size(); };
    QCOMPARE(timesRead(), 1);

    tagEditor.setMedia(server_client::Media());
    QCOMPARE(timesRead(), 1);
    tagEditor.startEditing();
    QCOMPARE(timesRead(), 2);

    bulkTagEditor.setMedia({server_client::Media()});
    QCOMPARE(timesRead(), 3);
    bulkTagEditor.setMedia({server_client::Media(), server_client::Media()});  // the same selection, grown
    QCOMPARE(timesRead(), 3);

    uploadTagEditor.load();
    QCOMPARE(timesRead(), 4);
}

// e.g. a namespace added since the login, while the upload page is open
void TestNamespaces::readingItAgainReachesEveryEditor()
{
    const UploadTagEditor uploadTagEditor(m_connection.get(), m_namespaces.get());
    BulkTagEditor bulkTagEditor(m_connection.get(), m_namespaces.get());
    fakes::logIn(*m_connection);
    QTRY_VERIFY(!m_namespaces->knownValues(QStringLiteral("category")).isEmpty());
    answerNamespaces(builtinNamespaces() + namespaceJson(QStringLiteral("weather"), false));

    bulkTagEditor.setMedia({server_client::Media()});

    QTRY_VERIFY(!rowOf(uploadTagEditor, QStringLiteral("weather")).isEmpty());
}

void TestNamespaces::keepsTheKnownValuesWhileReading()
{
    fakes::logIn(*m_connection);
    const QStringList known{QStringLiteral("photo"), QStringLiteral("artwork")};
    QTRY_COMPARE(m_namespaces->knownValues(QStringLiteral("category")), known);
    answerCategories({QStringLiteral("sketch")});
    m_server->holdAnswers = true;

    m_namespaces->load();

    QCOMPARE(m_namespaces->knownValues(QStringLiteral("category")), known);
    m_server->holdAnswers = false;
    m_server->releaseAnswers();
    QTRY_COMPARE(m_namespaces->knownValues(QStringLiteral("category")), QStringList{QStringLiteral("sketch")});
}

void TestNamespaces::keepsTheKnownValuesWithoutAnAnswer()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_namespaces->knownValues(QStringLiteral("category")).size(), 2);
    answerNamespaces(builtinNamespaces() + namespaceJson(QStringLiteral("weather"), false));
    m_server->answer("GET", tagsUrl, fakes::problem(500, "internal_error"));

    m_namespaces->load();

    QTRY_VERIFY(m_namespaces->find(QStringLiteral("weather")) != nullptr);
    QTRY_COMPARE(m_server->requestsTo("GET", tagsUrl).size(), 2);
    QTest::qWait(0);  // the refused answer is in
    QCOMPARE(m_namespaces->knownValues(QStringLiteral("category")).size(), 2);
}

void TestNamespaces::dropsAnAnswerToAnEarlierReading()
{
    fakes::logIn(*m_connection);
    const QStringList known{QStringLiteral("photo"), QStringLiteral("artwork")};
    QTRY_COMPARE(m_namespaces->knownValues(QStringLiteral("category")), known);
    m_server->holdAnswers = true;

    answerNamespaces(builtinNamespaces() + namespaceJson(QStringLiteral("weather"), false));
    m_namespaces->load();
    answerNamespaces(builtinNamespaces());
    m_namespaces->load();
    m_server->releaseAnswers();
    QTRY_COMPARE(m_server->requestsTo("GET", tagsUrl).size(), 2);  // for the second list only
    QVERIFY(m_namespaces->find(QStringLiteral("weather")) == nullptr);

    // The values asked for after that list come after the next reading has begun.
    m_server->releaseAnswers();
    answerCategories({QStringLiteral("sketch")});
    m_namespaces->load();
    m_server->releaseAnswers();
    QTRY_COMPARE(m_server->requestsTo("GET", tagsUrl).size(), 3);
    m_namespaces->load();
    m_server->releaseAnswers();
    QTRY_COMPARE(m_server->requestsTo("GET", tagsUrl).size(), 4);
    QCOMPARE(m_namespaces->knownValues(QStringLiteral("category")), known);
}

void TestNamespaces::forgetsThePreviousUsersValues()
{
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_namespaces->knownValues(QStringLiteral("category")).size(), 2);
    m_server->answer("GET", tagsUrl, fakes::problem(500, "internal_error"));
    m_server->answer("POST",
                     serverUrl + QStringLiteral("/api/v1/auth/tokens"),
                     fakes::jsonResponse(201,
                                         {{QStringLiteral("id"), 4},
                                          {QStringLiteral("token"), QStringLiteral("pk_other")},
                                          {QStringLiteral("user"),
                                           QJsonObject{{QStringLiteral("id"), 3},
                                                       {QStringLiteral("username"), QStringLiteral("kid")},
                                                       {QStringLiteral("role"), QStringLiteral("user")},
                                                       {QStringLiteral("may_delete_media"), false}}}}));

    m_connection->logOut();
    m_connection->logIn(QStringLiteral("kid"), QStringLiteral("a password"));
    QTRY_COMPARE(m_connection->state(), Connection::State::LoggedIn);

    QVERIFY(m_namespaces->knownValues(QStringLiteral("category")).isEmpty());
}

// Apart from the media's; the built-in ones are known before the answer.
void TestNamespaces::readsTheAlbumsOwnNamespaces()
{
    m_server->answer(
        "GET",
        serverUrl + QStringLiteral("/api/v1/album-namespaces"),
        fakes::jsonResponse(
            200,
            {{QStringLiteral("items"),
              QJsonArray{namespaceJson(QStringLiteral("category"), true, QJsonArray{QStringLiteral("comic")}),
                         namespaceJson(QStringLiteral("series"), false),
                         namespaceJson(QStringLiteral("meta"), false)}}}));
    const Namespaces albums(m_connection.get(), Namespaces::Kind::Albums);
    QCOMPARE(albums.names(),
             QSet<QString>({QStringLiteral("category"), QStringLiteral("general"), QStringLiteral("copyright")}));

    fakes::logIn(*m_connection);

    QTRY_VERIFY(albums.find(QStringLiteral("series")) != nullptr);
    QCOMPARE(albums.find(QStringLiteral("category"))->allowedValues, QStringList{QStringLiteral("comic")});
    QCOMPARE(albums.editable().size(), 2);  // not meta
}

}  // namespace photobook::tag_editor

QTEST_GUILESS_MAIN(photobook::tag_editor::TestNamespaces)

#include "TestNamespaces.moc"
