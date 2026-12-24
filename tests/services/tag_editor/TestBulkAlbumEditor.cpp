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

#include "BulkAlbumEditor.hpp"
#include "Connection.hpp"
#include "Namespaces.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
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
using server_client::Album;
using server_client::HttpRequest;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString api = serverUrl + QStringLiteral("/api/v1");
const QString bulkUrl = api + QStringLiteral("/albums/bulk-change");
const QString ratingName = QStringLiteral("rating");

Album albumWith(const QString& tag, const QStringList& tags)
{
    Album album;
    album.tag = tag;
    album.name = tag;
    album.rating = QStringLiteral("public");
    album.tags = tags;
    return album;
}

// Both sunny comics; one also of winter
QList<Album> twoAlbums()
{
    return {albumWith(QStringLiteral("trip"),
                      {QStringLiteral("category:comic"), QStringLiteral("general:sunny"), QStringLiteral("meta:2015")}),
            albumWith(QStringLiteral("garden"),
                      {QStringLiteral("category:comic"),
                       QStringLiteral("general:sunny"),
                       QStringLiteral("general:winter"),
                       QStringLiteral("meta:2015")})};
}

}  // namespace

// What it shares with the bulk editor of media is tested in TestBulkTagEditor. The user may give public and private.
class TestBulkAlbumEditor : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void showsTheRatingFirstAndTheTagsAllShare();
    void sendsAllChangesAtOnce();
    void sendsNoRatingThatIsKept();
    void makesTheRatingAutomaticAgain();
    void takesOnlyARatingTheUserMayGive();
    void clearKeepsTheRatingAgain();
    void takesAnAlbumTagAsAnyOther();
    void keepsTheChangesWhenTheServerRefuses();
    void refusesMoreAlbumsThanTheServerTakes();
    void changesNothingWithoutAlbums();
    void suggestsTheAlbumsTags();
    void showsRatingsAddedMeanwhile();

private:
    void selectAlbums(const QList<Album>& albums);
    QVariantMap ratingRow() const;
    QJsonObject sentBody() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Namespaces> m_albumNamespaces;
    std::unique_ptr<Namespaces> m_mediaNamespaces;
    std::unique_ptr<BulkAlbumEditor> m_editor;
};

void TestBulkAlbumEditor::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

// A change makes both albums portfolios.
void TestBulkAlbumEditor::init()
{
    m_editor.reset();
    m_albumNamespaces.reset();
    m_mediaNamespaces.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    const QJsonArray categories{QStringLiteral("comic"), QStringLiteral("portfolio")};
    m_server->answer("GET",
                     api + QStringLiteral("/album-namespaces"),
                     fakes::jsonResponse(200,
                                         {{QStringLiteral("items"),
                                           QJsonArray{namespaceJson(QStringLiteral("category"), true, categories),
                                                      namespaceJson(QStringLiteral("general"), false),
                                                      namespaceJson(QStringLiteral("album"), false),
                                                      namespaceJson(QStringLiteral("meta"), false)}}}));
    const QJsonArray ratings{QStringLiteral("public"), QStringLiteral("private")};
    m_server->answer(
        "GET",
        api + QStringLiteral("/namespaces"),
        fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray{namespaceJson(ratingName, true, ratings)}}}));
    m_server->answerWith("POST", bulkUrl, [](const HttpRequest&) {
        QJsonArray changed;
        for (const Album& album : twoAlbums())
        {
            QJsonObject json = fakes::albumJson(album.tag, 3, 7, QStringLiteral("2026-11-20T18:03:11Z"));
            json[QStringLiteral("tags")] = QJsonArray{QStringLiteral("category:portfolio")};
            changed.append(json);
        }

        return fakes::jsonResponse(200, {{QStringLiteral("items"), changed}});
    });

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_albumNamespaces = std::make_unique<Namespaces>(m_connection.get(), Namespaces::Kind::Albums);
    m_mediaNamespaces = std::make_unique<Namespaces>(m_connection.get());
    m_editor = std::make_unique<BulkAlbumEditor>(m_connection.get(), m_albumNamespaces.get(), m_mediaNamespaces.get());
}

// Once the server has said which categories and ratings there are
void TestBulkAlbumEditor::selectAlbums(const QList<Album>& albums)
{
    m_editor->setAlbums(albums);
    QTRY_VERIFY(!rowOf(*m_editor, QStringLiteral("album")).isEmpty());
    QTRY_COMPARE(ratingRow().value(QStringLiteral("options")).toStringList(),
                 QStringList({QStringLiteral("public"), QStringLiteral("private")}));
    QCOMPARE(m_editor->itemCount(), albums.size());
}

QVariantMap TestBulkAlbumEditor::ratingRow() const
{
    return rowOf(*m_editor, ratingName);
}

QJsonObject TestBulkAlbumEditor::sentBody() const
{
    const QList<HttpRequest> sent = m_server->requestsTo("POST", bulkUrl);
    return sent.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(sent.last().body).object();
}

void TestBulkAlbumEditor::showsTheRatingFirstAndTheTagsAllShare()
{
    selectAlbums(twoAlbums());

    const QAbstractListModel* rows = m_editor->namespaceRows();
    QCOMPARE(rows->index(0).data(rows->roleNames().key("namespaceName")).toString(), ratingName);
    // Kept as is, though both are public
    QVERIFY(ratingRow().value(QStringLiteral("dropdown")).toBool());
    QVERIFY(ratingRow().value(QStringLiteral("keepable")).toBool());
    QVERIFY(ratingRow().value(QStringLiteral("fixedValues")).toBool());
    QVERIFY(!ratingRow().value(QStringLiteral("mandatory")).toBool());
    QVERIFY(!ratingRow().value(QStringLiteral("changed")).toBool());
    QVERIFY(ratingRow().value(QStringLiteral("value")).toString().isEmpty());
    QCOMPARE(ratingRow().value(QStringLiteral("noneText")).toString(), QStringLiteral("Automatic"));
    QCOMPARE(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("value")).toString(),
             QStringLiteral("comic"));
    QVERIFY(!entryOf(*m_editor, QStringLiteral("general:sunny")).isEmpty());
    QVERIFY(entryOf(*m_editor, QStringLiteral("general:winter")).isEmpty());
    QVERIFY(rowOf(*m_editor, QStringLiteral("meta")).isEmpty());
    QVERIFY(!m_editor->hasChanges());
}

void TestBulkAlbumEditor::sendsAllChangesAtOnce()
{
    selectAlbums(twoAlbums());
    QSignalSpy applied(m_editor.get(), &BulkAlbumEditor::applied);
    QSignalSpy updated(m_editor.get(), &BulkAlbumEditor::albumsUpdated);
    QSignalSpy hasChanges(m_editor.get(), &BulkAlbumEditor::hasChangesChanged);

    QVERIFY(m_editor->setSingleValue(ratingName, QStringLiteral("private")));
    QVERIFY(m_editor->hasChanges());
    QCOMPARE(hasChanges.size(), 1);
    QVERIFY(ratingRow().value(QStringLiteral("changed")).toBool());
    QCOMPARE(ratingRow().value(QStringLiteral("value")).toString(), QStringLiteral("private"));
    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("portfolio")));
    QVERIFY(m_editor->removeTag(QStringLiteral("general:sunny")));
    QVERIFY(m_server->requestsTo("POST", bulkUrl).isEmpty());
    m_editor->apply();
    QTRY_COMPARE(applied.size(), 1);

    const QJsonObject body = sentBody();
    QCOMPARE(body.value(QStringLiteral("albums")).toArray(),
             QJsonArray({QStringLiteral("trip"), QStringLiteral("garden")}));
    QCOMPARE(body.value(QStringLiteral("add_tags")).toArray(), QJsonArray({QStringLiteral("category:portfolio")}));
    QCOMPARE(body.value(QStringLiteral("remove_tags")).toArray(), QJsonArray({QStringLiteral("general:sunny")}));
    QCOMPARE(body.value(ratingName).toString(), QStringLiteral("private"));

    // As the server has them now, with nothing left to apply
    QCOMPARE(updated.size(), 1);
    QCOMPARE(updated.first().first().value<QList<Album>>().size(), 2);
    QVERIFY(!m_editor->hasChanges() && !m_editor->isBusy());
    QVERIFY(!ratingRow().value(QStringLiteral("changed")).toBool());
    QCOMPARE(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("value")).toString(),
             QStringLiteral("portfolio"));
}

// Null would take a chosen one off.
void TestBulkAlbumEditor::sendsNoRatingThatIsKept()
{
    selectAlbums(twoAlbums());
    QVERIFY(m_editor->setSingleValue(ratingName, QStringLiteral("private")));

    m_editor->keepValue(ratingName);

    QVERIFY(!m_editor->hasChanges());
    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("Sunny Days")));
    m_editor->apply();
    QTRY_VERIFY(!sentBody().isEmpty());
    QVERIFY(!sentBody().contains(ratingName));
    QCOMPARE(sentBody().value(QStringLiteral("add_tags")).toArray(),
             QJsonArray({QStringLiteral("general:sunny_days")}));
}

void TestBulkAlbumEditor::makesTheRatingAutomaticAgain()
{
    selectAlbums(twoAlbums());

    QVERIFY(m_editor->setSingleValue(ratingName, {}));

    QVERIFY(m_editor->hasChanges());
    QVERIFY(ratingRow().value(QStringLiteral("changed")).toBool());
    QVERIFY(ratingRow().value(QStringLiteral("value")).toString().isEmpty());
    m_editor->apply();
    QTRY_VERIFY(sentBody().contains(ratingName));
    QVERIFY(sentBody().value(ratingName).isNull());
}

void TestBulkAlbumEditor::takesOnlyARatingTheUserMayGive()
{
    selectAlbums(twoAlbums());

    QVERIFY(!m_editor->setSingleValue(ratingName, QStringLiteral("restricted")));

    QVERIFY(!m_editor->hasChanges());
}

void TestBulkAlbumEditor::clearKeepsTheRatingAgain()
{
    selectAlbums(twoAlbums());
    QVERIFY(m_editor->setSingleValue(ratingName, QStringLiteral("private")));

    m_editor->clear();

    QVERIFY(!m_editor->hasChanges());
    QVERIFY(!ratingRow().value(QStringLiteral("changed")).toBool());
}

// In a namespace that happens to be called album: no photo's album is looked for.
void TestBulkAlbumEditor::takesAnAlbumTagAsAnyOther()
{
    selectAlbums(twoAlbums());

    QVERIFY(m_editor->addTag(QStringLiteral("album"), QStringLiteral("nowhere")));

    QVERIFY(m_server->requestsTo("GET", api + QStringLiteral("/albums/nowhere")).isEmpty());
}

void TestBulkAlbumEditor::keepsTheChangesWhenTheServerRefuses()
{
    m_server->answerWith("POST", bulkUrl, [](const HttpRequest&) {
        return fakes::jsonResponse(404,
                                   {{QStringLiteral("type"), QStringLiteral("t")},
                                    {QStringLiteral("title"), QStringLiteral("Not found")},
                                    {QStringLiteral("status"), 404},
                                    {QStringLiteral("code"), QStringLiteral("not_found")},
                                    {QStringLiteral("detail"), QStringLiteral("One does not exist.")}});
    });
    selectAlbums(twoAlbums());
    QSignalSpy applied(m_editor.get(), &BulkAlbumEditor::applied);
    QVERIFY(m_editor->setSingleValue(ratingName, QStringLiteral("private")));

    m_editor->apply();

    QTRY_VERIFY(!m_editor->errorMessage().isEmpty());
    QVERIFY(!m_editor->isBusy());
    QVERIFY(m_editor->hasChanges());
    QCOMPARE(ratingRow().value(QStringLiteral("value")).toString(), QStringLiteral("private"));
    QCOMPARE(applied.size(), 0);
}

void TestBulkAlbumEditor::refusesMoreAlbumsThanTheServerTakes()
{
    QList<Album> tooMany;
    for (int number = 0; number <= BulkAlbumEditor::maximumItemCount; ++number)
    {
        tooMany.append(albumWith(QStringLiteral("album_%1").arg(number), {}));
    }

    selectAlbums(tooMany);
    QVERIFY(m_editor->setSingleValue(ratingName, QStringLiteral("private")));
    m_editor->apply();

    QVERIFY(m_editor->errorMessage().contains(QStringLiteral("albums")));
    QVERIFY(m_server->requestsTo("POST", bulkUrl).isEmpty());
}

void TestBulkAlbumEditor::changesNothingWithoutAlbums()
{
    selectAlbums(twoAlbums());
    m_editor->setAlbums({});

    QVERIFY(!m_editor->setSingleValue(ratingName, QStringLiteral("private")));

    QCOMPARE(m_editor->namespaceRows()->rowCount(), 0);
    QVERIFY(!m_editor->hasChanges());
}

void TestBulkAlbumEditor::suggestsTheAlbumsTags()
{
    selectAlbums(twoAlbums());

    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("sun"));

    const auto requests = [this](const QString& path) { return m_server->requestsTo("GET", api + path).size(); };
    QTRY_COMPARE(requests(QStringLiteral("/album-tags")), 1);
    QCOMPARE(requests(QStringLiteral("/tags")), 0);
}

// The media's namespaces, which have the ratings, are loaded apart from the albums'.
void TestBulkAlbumEditor::showsRatingsAddedMeanwhile()
{
    selectAlbums(twoAlbums());
    const QStringList ratings{QStringLiteral("public"), QStringLiteral("friends"), QStringLiteral("private")};
    m_server->answer(
        "GET",
        api + QStringLiteral("/namespaces"),
        fakes::jsonResponse(200,
                            {{QStringLiteral("items"),
                              QJsonArray{namespaceJson(ratingName, true, QJsonArray::fromStringList(ratings))}}}));

    m_mediaNamespaces->load();

    QTRY_COMPARE(ratingRow().value(QStringLiteral("options")).toStringList(), ratings);
}

}  // namespace photobook::tag_editor

QTEST_GUILESS_MAIN(photobook::tag_editor::TestBulkAlbumEditor)

#include "TestBulkAlbumEditor.moc"
