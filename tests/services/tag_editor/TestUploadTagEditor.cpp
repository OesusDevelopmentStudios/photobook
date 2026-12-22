/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "Connection.hpp"
#include "Namespaces.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "UploadTagEditor.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"
#include "fakes/TagRows.hpp"

namespace photobook::tag_editor
{

namespace
{

using connection::Connection;
using fakes::entryOf;
using fakes::FakeServer;
using fakes::namespaceJson;
using fakes::rowOf;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString albumsUrl = serverUrl + QStringLiteral("/api/v1/albums");
const QString albumNamespaceName = QStringLiteral("album");
const QString lastChanged = QStringLiteral("2026-11-20T18:03:11Z");

}  // namespace

class TestUploadTagEditor : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void startsWithoutTags();
    void collectsTheTagsForEveryFile();
    void replacesTheValueOfAOneTagNamespace();
    void setsNoValue();
    void removesATag();
    void refusesAValueThatIsNotAllowed();
    void addsWhatIsTyped();
    void keepsTheOwnersOfTypedTags();
    void givesNothingIfWhatIsTypedIsRefused();
    void keepsTheTagsWhileBusy();
    void clearDropsTheTags();

    void addsOnlyAnAlbumThatExists();
    void handsOverTheTagsOnceTheNewAlbumIsMade();
    void waitsForATypedAlbum();
    void handsOverNothingWhenTheAlbumIsRefused();
    void makesNoAlbumWhoseTagWentAgain();
    void clearForgetsTheNewAlbum();

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Namespaces> m_namespaces;
    std::unique_ptr<UploadTagEditor> m_editor;
};

void TestUploadTagEditor::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

// Logged in from the last run, the namespaces loaded
void TestUploadTagEditor::init()
{
    m_editor.reset();
    m_namespaces.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    m_server->answer(
        "GET",
        serverUrl + QStringLiteral("/api/v1/namespaces"),
        fakes::jsonResponse(200,
                            {{QStringLiteral("items"),
                              QJsonArray{namespaceJson(QStringLiteral("category"), true),
                                         namespaceJson(QStringLiteral("author"), false),
                                         namespaceJson(QStringLiteral("rating"),
                                                       true,
                                                       QJsonArray{QStringLiteral("public"), QStringLiteral("private")}),
                                         namespaceJson(QStringLiteral("general"), false),
                                         namespaceJson(albumNamespaceName, false),
                                         namespaceJson(QStringLiteral("meta"), false)}}}));
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/tags"),
                     fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray()}}));
    // The album summer_trip exists; a new one is made as asked
    m_server->answer("GET",
                     albumsUrl + QStringLiteral("/summer_trip"),
                     fakes::jsonResponse(200, fakes::albumJson(QStringLiteral("summer_trip"), 1, 9, lastChanged)));
    m_server->answerWith("POST", albumsUrl, [](const server_client::HttpRequest& request) {
        const QString tag = QJsonDocument::fromJson(request.body).object().value(QStringLiteral("tag")).toString();
        return fakes::jsonResponse(201, fakes::albumJson(tag, 0, 0, lastChanged));
    });

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_namespaces = std::make_unique<Namespaces>(m_connection.get());
    m_editor = std::make_unique<UploadTagEditor>(m_connection.get(), m_namespaces.get());
    m_editor->load();
    QTRY_COMPARE(rowOf(*m_editor, QStringLiteral("rating")).value(QStringLiteral("options")).toStringList(),
                 QStringList({QStringLiteral("public"), QStringLiteral("private")}));
}

void TestUploadTagEditor::startsWithoutTags()
{
    const QVariantMap category = rowOf(*m_editor, QStringLiteral("category"));

    QVERIFY(category.value(QStringLiteral("dropdown")).toBool());
    QVERIFY(!category.value(QStringLiteral("keepable")).toBool());  // new files: nothing to keep
    QVERIFY(category.value(QStringLiteral("value")).toString().isEmpty());
    QVERIFY(!m_editor->hasChanges());
    QCOMPARE(m_editor->tagsToUpload(), QStringList());
    QVERIFY(rowOf(*m_editor, QStringLiteral("meta")).isEmpty());  // the server sets meta tags
}

void TestUploadTagEditor::collectsTheTagsForEveryFile()
{
    QSignalSpy hasChangesChanged(m_editor.get(), &UploadTagEditor::hasChangesChanged);

    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("photo")));
    QVERIFY(m_editor->addTag(QStringLiteral("author"), QStringLiteral("Sample Artist")));
    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach")));

    QCOMPARE(m_editor->tagsToUpload(),
             QStringList({QStringLiteral("category:photo"),
                          QStringLiteral("author:sample_artist"),
                          QStringLiteral("general:beach")}));
    QVERIFY(m_editor->hasChanges());
    QCOMPARE(hasChangesChanged.count(), 1);
    QCOMPARE(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("value")).toString(),
             QStringLiteral("photo"));
}

void TestUploadTagEditor::replacesTheValueOfAOneTagNamespace()
{
    m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("photo"));

    m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("artwork"));

    QCOMPARE(m_editor->tagsToUpload(), QStringList{QStringLiteral("category:artwork")});
}

void TestUploadTagEditor::setsNoValue()
{
    m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("photo"));
    QVERIFY(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("changed")).toBool());

    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QString()));

    QCOMPARE(m_editor->tagsToUpload(), QStringList());
    QVERIFY(!rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("changed")).toBool());
}

void TestUploadTagEditor::removesATag()
{
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach"));

    QVERIFY(m_editor->removeTag(QStringLiteral("general:beach")));

    QVERIFY(!m_editor->hasChanges());
}

void TestUploadTagEditor::refusesAValueThatIsNotAllowed()
{
    QVERIFY(!m_editor->setSingleValue(QStringLiteral("rating"), QStringLiteral("maybe")));

    QVERIFY(m_editor->errorMessage().contains(QStringLiteral("public, private")));
}

// Typed, not added yet: sent as well, as the user expects
void TestUploadTagEditor::addsWhatIsTyped()
{
    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("Sunset"));
    QVERIFY(m_editor->hasChanges());

    QCOMPARE(m_editor->tagsToUpload(), QStringList{QStringLiteral("general:sunset")});
    QVERIFY(m_editor->typedName(QStringLiteral("general")).isEmpty());
}

void TestUploadTagEditor::keepsTheOwnersOfTypedTags()
{
    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("Hero@Sample Studio")));
    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("Screenshot@Sample Studio")));

    QCOMPARE(m_editor->tagsToUpload(),
             QStringList(
                 {QStringLiteral("general:hero@sample_studio"), QStringLiteral("category:screenshot@sample_studio")}));
    const QVariantMap hero = entryOf(*m_editor, QStringLiteral("general:hero@sample_studio"));
    QCOMPARE(hero.value(QStringLiteral("name")).toString(), QStringLiteral("hero"));
    QCOMPARE(hero.value(QStringLiteral("owner")).toString(), QStringLiteral("sample_studio"));
    QCOMPARE(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("value")).toString(),
             QStringLiteral("screenshot@sample_studio"));
}

void TestUploadTagEditor::givesNothingIfWhatIsTypedIsRefused()
{
    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("beach,sand"));

    QCOMPARE(m_editor->tagsToUpload(), std::nullopt);
    QVERIFY(!m_editor->errorMessage().isEmpty());
    QCOMPARE(m_editor->typedName(QStringLiteral("general")), QStringLiteral("beach,sand"));  // to correct it
}

void TestUploadTagEditor::keepsTheTagsWhileBusy()
{
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach"));
    QSignalSpy busyChanged(m_editor.get(), &UploadTagEditor::busyChanged);

    m_editor->setBusy(true);

    QVERIFY(m_editor->isBusy());
    QCOMPARE(busyChanged.count(), 1);
    QVERIFY(!m_editor->addTag(QStringLiteral("general"), QStringLiteral("sea")));
    QVERIFY(!m_editor->removeTag(QStringLiteral("general:beach")));
    QCOMPARE(m_editor->tagsToUpload(), QStringList{QStringLiteral("general:beach")});
}

void TestUploadTagEditor::clearDropsTheTags()
{
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach"));
    m_editor->setTypedName(QStringLiteral("author"), QStringLiteral("restrictedUser"));

    m_editor->clear();

    QVERIFY(!m_editor->hasChanges());
    QVERIFY(m_editor->typedName(QStringLiteral("author")).isEmpty());
}

void TestUploadTagEditor::addsOnlyAnAlbumThatExists()
{
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("nowhere"));
    m_editor->addTag(albumNamespaceName, QStringLiteral("nowhere"));
    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("Summer Trip"));

    m_editor->addTag(albumNamespaceName, QStringLiteral("Summer Trip"));

    QTRY_COMPARE(m_editor->tagsToUpload(), QStringList{QStringLiteral("album:summer_trip")});
}

// Made before any file goes, and only once
void TestUploadTagEditor::handsOverTheTagsOnceTheNewAlbumIsMade()
{
    QVERIFY(m_editor->addNewAlbum(QStringLiteral("party"), QStringLiteral("Party"), QStringLiteral("comic")));
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach"));
    QVERIFY(m_server->requestsTo("POST", albumsUrl).isEmpty());
    QList<QStringList> handedOver;

    m_editor->prepareUpload([&handedOver](const QStringList& tags) { handedOver.append(tags); });
    m_editor->prepareUpload([&handedOver](const QStringList& tags) { handedOver.append(tags); });

    QTRY_COMPARE(handedOver.size(), 2);
    QCOMPARE(handedOver.first(), QStringList({QStringLiteral("album:party"), QStringLiteral("general:beach")}));
    const QList<server_client::HttpRequest> made = m_server->requestsTo("POST", albumsUrl);
    QCOMPARE(made.size(), 1);
    const QJsonObject album = QJsonDocument::fromJson(made.first().body).object();
    QCOMPARE(album.value(QStringLiteral("name")).toString(), QStringLiteral("Party"));
    QCOMPARE(album.value(QStringLiteral("tags")).toArray(), QJsonArray{QStringLiteral("category:comic")});
    QVERIFY(!m_editor->isBusy());
}

void TestUploadTagEditor::waitsForATypedAlbum()
{
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("summer trip"));
    QList<QStringList> handedOver;
    m_server->holdAnswers = true;

    m_editor->prepareUpload([&handedOver](const QStringList& tags) { handedOver.append(tags); });

    QTRY_COMPARE(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/summer_trip")).size(), 1);
    QVERIFY(m_editor->isBusy());
    m_server->holdAnswers = false;
    m_server->releaseAnswers();
    QTRY_COMPARE(handedOver.size(), 1);
    QCOMPARE(handedOver.first(), QStringList{QStringLiteral("album:summer_trip")});
}

void TestUploadTagEditor::handsOverNothingWhenTheAlbumIsRefused()
{
    m_server->answerWith(
        "POST", albumsUrl, [](const server_client::HttpRequest&) { return fakes::problem(409, "album_exists"); });
    m_editor->addNewAlbum(QStringLiteral("party"), {}, {});
    bool handedOver = false;

    m_editor->prepareUpload([&handedOver](const QStringList&) { handedOver = true; });

    QTRY_VERIFY(!m_editor->errorMessage().isEmpty());
    QVERIFY(!handedOver);
    QVERIFY(!m_editor->isBusy());
    QCOMPARE(m_editor->tagsToUpload(), QStringList{QStringLiteral("album:party")});
}

// Typed in again, the tag is an album's that does not exist.
void TestUploadTagEditor::makesNoAlbumWhoseTagWentAgain()
{
    m_editor->addNewAlbum(QStringLiteral("party"), {}, {});
    m_editor->removeTag(QStringLiteral("album:party"));

    m_editor->setTypedName(albumNamespaceName, QStringLiteral("party"));
    m_editor->addTag(albumNamespaceName, QStringLiteral("party"));

    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));
}

void TestUploadTagEditor::clearForgetsTheNewAlbum()
{
    m_editor->addNewAlbum(QStringLiteral("party"), {}, {});
    m_editor->clear();

    m_editor->addTag(albumNamespaceName, QStringLiteral("party"));

    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));
}

}  // namespace photobook::tag_editor

QTEST_GUILESS_MAIN(photobook::tag_editor::TestUploadTagEditor)

#include "TestUploadTagEditor.moc"
