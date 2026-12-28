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

#include "AlbumEditor.hpp"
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
using fakes::isMarked;
using fakes::namespaceJson;
using fakes::rowOf;
using server_client::HttpRequest;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString api = serverUrl + QStringLiteral("/api/v1");
const QString tripUrl = api + QStringLiteral("/albums/trip_2015");

QJsonObject tripJson()
{
    QJsonObject trip = fakes::albumJson(QStringLiteral("trip_2015"), 3, 7, QStringLiteral("2026-11-20T18:03:11Z"));
    trip[QStringLiteral("name")] = QStringLiteral("Our Trip");
    trip[QStringLiteral("tags")] =
        QJsonArray{QStringLiteral("category:comic"), QStringLiteral("general:sunny"), QStringLiteral("meta:2015")};
    return trip;
}

}  // namespace

// The album trip_2015, "Our Trip", is rated public by its media; the user may also give private.
class TestAlbumEditor : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void showsTheAlbum();
    void saysWhenThereIsNoSuchAlbum();
    void showsTheAlbumOpenedLast();
    void sendsOnlyWhatChanged();
    void theSameTagWrittenOtherwiseIsNoChange();
    void takesAChosenRatingOff();
    void showsTheAlbumAsSaved();
    void keepsTheChangesWhenTheTagIsTaken();
    void cancelDropsTheChanges();
    void changesNothingWhileNotEditing();
    void anotherAlbumEndsEditing();
    void anAlbumLeftWhileSavingIsStillSaved();
    void refreshesOnceEditingEnds();
    void aRefreshInVainLeavesItAsItWas();
    void isEmptyOnceLoggedOut();

private:
    void openTheTrip();
    void chooseRating(const QString& rating);
    QVariantMap ratingRow() const;
    QJsonObject sentBody() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Namespaces> m_albumNamespaces;
    std::unique_ptr<Namespaces> m_mediaNamespaces;
    std::unique_ptr<AlbumEditor> m_editor;
};

void TestAlbumEditor::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

void TestAlbumEditor::init()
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
                                                      namespaceJson(QStringLiteral("meta"), false)}}}));
    const QJsonArray ratings{QStringLiteral("public"), QStringLiteral("private")};
    m_server->answer(
        "GET",
        api + QStringLiteral("/namespaces"),
        fakes::jsonResponse(
            200, {{QStringLiteral("items"), QJsonArray{namespaceJson(QStringLiteral("rating"), true, ratings)}}}));
    m_server->answer("GET", tripUrl, fakes::jsonResponse(200, tripJson()));

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_albumNamespaces = std::make_unique<Namespaces>(m_connection.get(), Namespaces::Kind::Albums);
    m_mediaNamespaces = std::make_unique<Namespaces>(m_connection.get());
    m_editor = std::make_unique<AlbumEditor>(m_connection.get(), m_albumNamespaces.get(), m_mediaNamespaces.get());
}

void TestAlbumEditor::openTheTrip()
{
    m_editor->openAlbum(QStringLiteral("trip_2015"));
    QTRY_VERIFY(m_editor->canEdit());
    QTRY_VERIFY(!rowOf(*m_editor, QStringLiteral("category")).isEmpty());
}

QVariantMap TestAlbumEditor::ratingRow() const
{
    return rowOf(*m_editor, QStringLiteral("rating"));
}

// Once the server has said which there are
void TestAlbumEditor::chooseRating(const QString& rating)
{
    QTRY_VERIFY(ratingRow().value(QStringLiteral("options")).toStringList().contains(rating));
    QVERIFY(m_editor->setSingleValue(QStringLiteral("rating"), rating));
}

QJsonObject TestAlbumEditor::sentBody() const
{
    const QList<HttpRequest> sent = m_server->requestsTo("PATCH", tripUrl);
    return sent.isEmpty() ? QJsonObject() : QJsonDocument::fromJson(sent.last().body).object();
}

void TestAlbumEditor::showsTheAlbum()
{
    QVERIFY(!m_editor->canEdit());

    openTheTrip();

    QCOMPARE(m_editor->albumTag(), QStringLiteral("trip_2015"));
    QCOMPARE(m_editor->albumName(), QStringLiteral("Our Trip"));
    QCOMPARE(m_editor->rating(), QStringLiteral("public"));
    QVERIFY(!m_editor->ratingIsChosen());
    QVERIFY(!m_editor->isEditing() && !m_editor->hasChanges());
    // As on a photo, before the album's tags; the rating is that of its media
    QCOMPARE(entryOf(*m_editor, QStringLiteral("album:trip_2015")).value(QStringLiteral("name")).toString(),
             QStringLiteral("trip_2015"));
    QVERIFY(!isMarked(*m_editor, QStringLiteral("album:trip_2015")));
    QVERIFY(isMarked(*m_editor, QStringLiteral("rating:public")));
    for (const QString& tag :
         {QStringLiteral("category:comic"), QStringLiteral("general:sunny"), QStringLiteral("meta:2015")})
    {
        QVERIFY2(!entryOf(*m_editor, tag).isEmpty(), qPrintable(tag));
    }
}

// e.g. removed meanwhile, or one the user may not know of
void TestAlbumEditor::saysWhenThereIsNoSuchAlbum()
{
    m_editor->openAlbum(QStringLiteral("nowhere"));

    QTRY_VERIFY(!m_editor->errorMessage().isEmpty());
    QVERIFY(!m_editor->canEdit());
    QVERIFY(m_editor->albumTag().isEmpty());
}

void TestAlbumEditor::showsTheAlbumOpenedLast()
{
    m_server->answer(
        "GET",
        api + QStringLiteral("/albums/garden"),
        fakes::jsonResponse(200,
                            fakes::albumJson(QStringLiteral("garden"), 1, 9, QStringLiteral("2026-11-20T18:03:11Z"))));
    m_server->holdAnswers = true;
    m_editor->openAlbum(QStringLiteral("trip_2015"));
    m_editor->openAlbum(QStringLiteral("garden"));
    QTRY_COMPARE(m_server->requestsTo("GET", api + QStringLiteral("/albums/garden")).size(), 1);

    m_server->releaseAnswer(1);  // the later one's first…
    m_server->releaseAnswers();  // …and then the one left

    QTRY_COMPARE(m_editor->albumTag(), QStringLiteral("garden"));
    QTest::qWait(50);
    QCOMPARE(m_editor->albumTag(), QStringLiteral("garden"));
}

void TestAlbumEditor::sendsOnlyWhatChanged()
{
    openTheTrip();
    m_server->answer("PATCH", tripUrl, fakes::jsonResponse(200, tripJson()));
    m_editor->startEditing();
    QCOMPARE(m_editor->newName(), QStringLiteral("Our Trip"));
    QCOMPARE(m_editor->newTag(), QStringLiteral("trip_2015"));
    QTRY_COMPARE(ratingRow().value(QStringLiteral("options")).toStringList(),
                 QStringList({QStringLiteral("public"), QStringLiteral("private")}));
    QVERIFY(ratingRow().value(QStringLiteral("value")).toString().isEmpty());  // none chosen
    QCOMPARE(ratingRow().value(QStringLiteral("noneText")).toString(), QStringLiteral("Automatic"));

    m_editor->setNewName(QStringLiteral(" Our Journey "));
    QVERIFY(m_editor->hasChanges());
    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("portfolio")));
    QVERIFY(m_editor->removeTag(QStringLiteral("general:sunny")));
    m_editor->save();

    QTRY_VERIFY(!sentBody().isEmpty());
    QCOMPARE(sentBody(),
             QJsonObject({{QStringLiteral("name"), QStringLiteral("Our Journey")},
                          {QStringLiteral("add_tags"), QJsonArray{QStringLiteral("category:portfolio")}},
                          {QStringLiteral("remove_tags"), QJsonArray{QStringLiteral("general:sunny")}}}));
}

void TestAlbumEditor::theSameTagWrittenOtherwiseIsNoChange()
{
    openTheTrip();
    m_editor->startEditing();

    for (const QString& same : {QStringLiteral("Trip 2015"), QStringLiteral(" trip_2015 ")})
    {
        m_editor->setNewTag(same);
        QVERIFY2(!m_editor->hasChanges(), qPrintable(same));
    }

    m_editor->setNewTag(QStringLiteral("trip 2016"));
    QVERIFY(m_editor->hasChanges());
    m_editor->setNewTag(QStringLiteral("a/b"));  // the server says what is wrong with it
    QVERIFY(m_editor->hasChanges());
}

void TestAlbumEditor::takesAChosenRatingOff()
{
    QJsonObject trip = tripJson();
    trip[QStringLiteral("rating")] = QStringLiteral("private");
    trip[QStringLiteral("rating_is_chosen")] = true;
    m_server->answer("GET", tripUrl, fakes::jsonResponse(200, trip));
    openTheTrip();
    m_editor->startEditing();
    QTRY_COMPARE(ratingRow().value(QStringLiteral("value")).toString(), QStringLiteral("private"));
    QVERIFY(!m_editor->hasChanges());

    QVERIFY(m_editor->setSingleValue(QStringLiteral("rating"), {}));
    QVERIFY(ratingRow().value(QStringLiteral("value")).toString().isEmpty());
    QVERIFY(ratingRow().value(QStringLiteral("changed")).toBool());
    m_editor->save();

    QTRY_VERIFY(!sentBody().isEmpty());
    QVERIFY(sentBody().contains(QStringLiteral("rating")));
    QVERIFY(sentBody().value(QStringLiteral("rating")).isNull());
}

void TestAlbumEditor::showsTheAlbumAsSaved()
{
    openTheTrip();
    QJsonObject changed = tripJson();
    changed[QStringLiteral("tag")] = QStringLiteral("our_journey");
    changed[QStringLiteral("rating")] = QStringLiteral("private");
    changed[QStringLiteral("rating_is_chosen")] = true;
    m_server->answer("PATCH", tripUrl, fakes::jsonResponse(200, changed));
    QSignalSpy saved(m_editor.get(), &AlbumEditor::saved);
    m_editor->startEditing();
    m_editor->setNewTag(QStringLiteral("Our Journey"));
    chooseRating(QStringLiteral("private"));

    m_editor->save();

    QTRY_COMPARE(saved.size(), 1);
    QCOMPARE(saved.first().first().toString(), QStringLiteral("trip_2015"));
    QCOMPARE(sentBody().value(QStringLiteral("tag")).toString(), QStringLiteral("Our Journey"));
    QCOMPARE(sentBody().value(QStringLiteral("rating")).toString(), QStringLiteral("private"));
    QCOMPARE(m_editor->albumTag(), QStringLiteral("our_journey"));
    QCOMPARE(m_editor->rating(), QStringLiteral("private"));
    QVERIFY(m_editor->ratingIsChosen());
    QVERIFY(!entryOf(*m_editor, QStringLiteral("rating:private")).isEmpty());
    QVERIFY(!isMarked(*m_editor, QStringLiteral("rating:private")));
    QVERIFY(!m_editor->isEditing() && !m_editor->hasChanges() && !m_editor->isBusy());
}

void TestAlbumEditor::keepsTheChangesWhenTheTagIsTaken()
{
    openTheTrip();
    m_server->answer("PATCH", tripUrl, fakes::problem(409, "album_exists"));
    m_editor->startEditing();
    m_editor->setNewTag(QStringLiteral("garden "));

    m_editor->save();

    QTRY_COMPARE(m_editor->errorMessage(), QStringLiteral("There is an album called “garden” already."));
    QVERIFY(m_editor->isEditing() && m_editor->hasChanges() && !m_editor->isBusy());
    m_editor->setNewTag(QStringLiteral("garden_2"));
    QVERIFY(m_editor->errorMessage().isEmpty());
}

void TestAlbumEditor::cancelDropsTheChanges()
{
    openTheTrip();
    m_editor->startEditing();
    m_editor->setNewName(QStringLiteral("Another"));
    m_editor->setNewTag(QStringLiteral("another"));
    chooseRating(QStringLiteral("private"));
    QVERIFY(!m_editor->setSingleValue(QStringLiteral("rating"), QStringLiteral("nonsense")));

    m_editor->cancel();

    QVERIFY(!m_editor->isEditing() && !m_editor->hasChanges());
    m_editor->startEditing();
    QCOMPARE(m_editor->newName(), QStringLiteral("Our Trip"));
    QCOMPARE(m_editor->newTag(), QStringLiteral("trip_2015"));
    QVERIFY(ratingRow().value(QStringLiteral("value")).toString().isEmpty());
}

void TestAlbumEditor::changesNothingWhileNotEditing()
{
    openTheTrip();

    m_editor->setNewName(QStringLiteral("Another"));
    m_editor->save();

    QCOMPARE(m_editor->newName(), QStringLiteral("Our Trip"));
    QVERIFY(!m_editor->hasChanges());
    QVERIFY(sentBody().isEmpty());
}

void TestAlbumEditor::anotherAlbumEndsEditing()
{
    openTheTrip();
    m_editor->startEditing();
    m_editor->setNewName(QStringLiteral("Another"));

    m_editor->openAlbum(QStringLiteral("nowhere"));

    QVERIFY(!m_editor->isEditing() && !m_editor->hasChanges() && !m_editor->canEdit());
    QVERIFY(m_editor->albumName().isEmpty());
}

// The lists hear of it; the album open by then stays.
void TestAlbumEditor::anAlbumLeftWhileSavingIsStillSaved()
{
    openTheTrip();
    m_server->answer("PATCH", tripUrl, fakes::jsonResponse(200, tripJson()));
    QSignalSpy saved(m_editor.get(), &AlbumEditor::saved);
    m_editor->startEditing();
    m_editor->setNewName(QStringLiteral("Another"));
    m_server->holdAnswers = true;
    m_editor->save();
    QTRY_VERIFY(!sentBody().isEmpty());
    m_editor->openAlbum(QStringLiteral("nowhere"));

    m_server->holdAnswers = false;
    m_server->releaseAnswers();

    QTRY_COMPARE(saved.size(), 1);
    QVERIFY(m_editor->albumTag().isEmpty());
    QVERIFY(!m_editor->isBusy());
}

// e.g. after a photo was taken out, with it the album's rating
void TestAlbumEditor::refreshesOnceEditingEnds()
{
    m_editor->refresh();  // none open
    openTheTrip();
    QJsonObject stricter = tripJson();
    stricter[QStringLiteral("rating")] = QStringLiteral("private");
    m_server->answer("GET", tripUrl, fakes::jsonResponse(200, stricter));

    m_editor->startEditing();
    m_editor->refresh();
    QCOMPARE(m_server->requestsTo("GET", tripUrl).size(), 1);
    m_editor->cancel();
    QTRY_COMPARE(m_editor->rating(), QStringLiteral("private"));

    m_server->holdAnswers = true;
    m_editor->refresh();
    m_editor->startEditing();  // begun before the answer
    m_editor->setNewName(QStringLiteral("Another"));
    m_server->holdAnswers = false;
    m_server->releaseAnswers();
    QTest::qWait(50);
    QVERIFY(m_editor->isEditing());
    QCOMPARE(m_editor->newName(), QStringLiteral("Another"));
}

void TestAlbumEditor::aRefreshInVainLeavesItAsItWas()
{
    openTheTrip();
    m_server->answer("GET", tripUrl, fakes::problem(500, "internal"));
    m_editor->refresh();
    QTRY_COMPARE(m_server->requestsTo("GET", tripUrl).size(), 2);
    QTest::qWait(50);
    QCOMPARE(m_editor->albumName(), QStringLiteral("Our Trip"));
    QVERIFY(m_editor->errorMessage().isEmpty());

    m_server->answer("GET", tripUrl, fakes::problem(404, "not_found"));  // gone
    m_editor->refresh();
    QTRY_VERIFY(!m_editor->canEdit());
}

void TestAlbumEditor::isEmptyOnceLoggedOut()
{
    openTheTrip();

    m_connection->logOut();

    QVERIFY(!m_editor->canEdit());
    QVERIFY(m_editor->albumTag().isEmpty());
}

}  // namespace photobook::tag_editor

QTEST_GUILESS_MAIN(photobook::tag_editor::TestAlbumEditor)

#include "TestAlbumEditor.moc"
