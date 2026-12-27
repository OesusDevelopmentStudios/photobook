/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

#include "Connection.hpp"
#include "Namespaces.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "TagEditor.hpp"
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
using fakes::isBeingKept;
using fakes::isMarked;
using fakes::namespaceJson;
using fakes::rowOf;
using server_client::HttpRequest;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString countsUrl = serverUrl + QStringLiteral("/api/v1/media/5/tag-counts");
const QString tagChangesUrl = serverUrl + QStringLiteral("/api/v1/media/bulk-tags");
const QString summer = QStringLiteral("general:summer");
const QString albumsUrl = serverUrl + QStringLiteral("/api/v1/albums");
const QString albumNamespaceName = QStringLiteral("album");
const QString lastChanged = QStringLiteral("2026-11-20T18:03:11Z");

// A photo of the library, as the search gave it
server_client::Media beachPhoto()
{
    server_client::Media image;
    image.id = 5;
    image.originalFilename = QStringLiteral("beach.jpg");
    image.takenAt = QDateTime(QDate(2025, 7, 14), QTime(18, 3));
    image.tags = {QStringLiteral("category:photo"), QStringLiteral("general:summer"), QStringLiteral("meta:jpeg")};
    return image;
}

QStringList namespacesShown(const TagEditor& editor)
{
    const QAbstractListModel* rows = editor.namespaceRows();
    QStringList namespaces;
    for (int row = 0; row < rows->rowCount(); ++row)
    {
        namespaces.append(rows->index(row).data(rows->roleNames().key("namespaceName")).toString());
    }

    return namespaces;
}

// The image count shown with a tag; -1 while unknown, -2 if the tag is not shown
int countShown(const TagEditor& editor, const QString& tagText)
{
    const QAbstractListModel* rows = editor.namespaceRows();
    const int tagsRole = rows->roleNames().key("tags");
    for (int row = 0; row < rows->rowCount(); ++row)
    {
        for (const QVariant& entry : rows->index(row).data(tagsRole).toList())
        {
            const QVariantMap tag = entry.toMap();
            if (tag.value(QStringLiteral("tag")).toString() == tagText)
            {
                return tag.value(QStringLiteral("count")).toInt();
            }
        }
    }

    return -2;
}

// What the edit view shows of each tag: {tag: change}, e.g. {"general:beach": Added}
QHash<QString, TagEditor::Change> changesShown(const TagEditor& editor)
{
    QHash<QString, TagEditor::Change> changes;
    const QAbstractListModel* rows = editor.namespaceRows();
    const int tagsRole = rows->roleNames().key("tags");
    for (int row = 0; row < rows->rowCount(); ++row)
    {
        for (const QVariant& entry : rows->index(row).data(tagsRole).toList())
        {
            const QVariantMap tag = entry.toMap();
            changes.insert(tag.value(QStringLiteral("tag")).toString(),
                           static_cast<TagEditor::Change>(tag.value(QStringLiteral("change")).toInt()));
        }
    }

    return changes;
}

}  // namespace

// The server has a custom one-tag namespace "weather", and the ratings public and private.
class TestTagEditor : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void needsALibraryImage();
    void showsTheImagesTagsByNamespace();
    void putsTheServersOwnNamespacesLast();
    void showsTheOwnersBeforeTheFilesData();
    void showsANamespaceTheServerHasNotListed();
    void showsEachTagsImageCountOnceKnown();
    void asksForTheCountsOncePerImage();
    void asksForNewCountsAfterASave();
    void keepsTheCountsWhileEditing();
    void showsARowPerNamespace();
    void collectsChangesUntilSaved();
    void savesAllChangesInOnePatch();
    void cancelDropsTheChanges();
    void tidiesTypedNames();
    void refusesAnInvalidName();
    void announcesEachMessage();
    void dropsTheSuggestionsOfAnAddedName();
    void addsAnOwnedTag();
    void marksTheAutomaticTags();
    void keepsAnAutomaticTagUntilPressedAgain();
    void keepsOnlyAutomaticTags();
    void keepsNothingWhileNotEditingOrSaving();
    void keepAndRemoveExcludeEachOther();
    void typingAnAutomaticTagKeepsIt();
    void savesTheKeptTagsWithTheAdditions();
    void cancelDropsWhatWasKept();
    void keepingAnOwnedTagTakesTheMarkOffItsCopyrightTag();
    void addingATagOfTheSameOwnerTakesTheMarkOffItsCopyrightTag();
    void keepingAGamesTagTakesTheMarkOffItsStudio();
    void aCopyrightTagCannotGoBeforeItsOwnersTags();
    void aCopyrightTagWithoutOwnedTagsCanGo();
    void aValueReplacedIsNotKept();
    void anAutomaticValueChosenAgainComesBackAutomatic();
    void choosingTheAutomaticValueItHasChangesNothing();
    void keepsTheOwnerOfAOneTagValue();
    void dropsAnAddedTagWhenRemoved();

    void setsTheValueOfAOneTagNamespace();
    void setsNoValue();
    void keepsTheImagesOwnValue();
    void offersTheAllowedRatings();
    void refusesAValueThatIsNotAllowed();
    void offersTheKnownValuesOfAOneTagNamespace();
    void asksAgainForTheNextLogin();
    void givesACustomNamespaceNoDropdown();

    void changesNothingOutsideEditingOrWhileSaving();
    void removesOnlyATagThatIsThere();
    void keepsTheValueAfterChoosingNone();
    void suggestsNoTagTheItemHasAfterTheChanges();
    void countsATypedNameAsAChange();
    void savesTheTypedNamesToo();
    void doesNotSaveARefusedTypedName();
    void cancelClearsTheTypedNames();
    void keepsTheRowsWhileTagsChange();

    void keepsTheChangesWhenTheServerRefuses();
    void keepsWhatWasKeptWhenTheServerRefuses();
    void keepsTheChangesWhenTheItemIsGone();
    void anotherImageEndsEditing();

    void addsAnAlbumThatExists();
    void refusesAnAlbumThatDoesNotExist();
    void asksAgainForAnUnknownAlbum();
    void dropsTheAnswerOnceTheUserTypedOn();
    void savesATypedAlbumOnceItIsKnown();
    void savesNothingWithATypedAlbumThatDoesNotExist();
    void makesANewAlbumBeforeTheChanges();
    void makesNoAlbumWhoseTagWentAgain();
    void keepsTheChangesWhenTheAlbumIsRefused();
    void makesANewAlbumOnlyOnce();
    void cancelForgetsTheNewAlbum();

private:
    void startEditingTheBeachPhoto();
    void startEditingWithAutomaticTags(const QStringList& tags, const QStringList& autoTags);
    void startEditingWithAnOwnedAutomaticTag();
    void useServerWithCopyrightNamespace();
    void useServerWithAlbums();

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Namespaces> m_namespaces;
    std::unique_ptr<TagEditor> m_editor;
};

void TestTagEditor::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

// Logged in from the last run
void TestTagEditor::init()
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
                                         namespaceJson(QStringLiteral("weather"), true),
                                         namespaceJson(QStringLiteral("meta"), false)}}}));
    // The categories in use, most used first
    m_server->answerWith("GET", serverUrl + QStringLiteral("/api/v1/tags"), [](const HttpRequest& request) {
        QJsonArray items;
        if (QUrlQuery(request.url).queryItemValue(QStringLiteral("namespace")) == QLatin1String("category"))
        {
            items = {QJsonObject{{QStringLiteral("tag"), QStringLiteral("category:photo")},
                                 {QStringLiteral("media_count"), 9}},
                     QJsonObject{{QStringLiteral("tag"), QStringLiteral("category:artwork")},
                                 {QStringLiteral("media_count"), 4}}};
        }

        return fakes::jsonResponse(200, {{QStringLiteral("items"), items}});
    });
    const auto tagCount = [](const char* tag, int mediaCount) {
        return QJsonObject{{QStringLiteral("tag"), QString::fromLatin1(tag)},
                           {QStringLiteral("media_count"), mediaCount}};
    };
    m_server->answer("GET",
                     countsUrl,
                     fakes::jsonResponse(200,
                                         {{QStringLiteral("items"),
                                           QJsonArray{tagCount("category:photo", 1200),
                                                      tagCount("general:summer", 412),
                                                      tagCount("meta:jpeg", 9800)}}}));
    m_server->answerWith("POST", tagChangesUrl, [](const HttpRequest&) {
        QJsonObject image = fakes::imageJson(5);
        image[QStringLiteral("tags")] = QJsonArray{QStringLiteral("category:photo"), QStringLiteral("general:sunset")};
        return fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray{image}}});
    });

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_namespaces = std::make_unique<Namespaces>(m_connection.get());
    m_editor = std::make_unique<TagEditor>(m_connection.get(), m_namespaces.get());
}

// A server whose namespaces are category, general, meta and copyright, listed in that order; a new editor for it
void TestTagEditor::useServerWithCopyrightNamespace()
{
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/namespaces"),
                     fakes::jsonResponse(200,
                                         {{QStringLiteral("items"),
                                           QJsonArray{namespaceJson(QStringLiteral("category"), true),
                                                      namespaceJson(QStringLiteral("general"), false),
                                                      namespaceJson(QStringLiteral("meta"), false),
                                                      namespaceJson(QStringLiteral("copyright"), false)}}}));
    m_namespaces = std::make_unique<Namespaces>(m_connection.get());
    m_editor = std::make_unique<TagEditor>(m_connection.get(), m_namespaces.get());
}

// A server whose namespaces are category, general, album and meta, with the album summer_trip; a new editor for it,
// editing the beach photo
void TestTagEditor::useServerWithAlbums()
{
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/namespaces"),
                     fakes::jsonResponse(200,
                                         {{QStringLiteral("items"),
                                           QJsonArray{namespaceJson(QStringLiteral("category"), true),
                                                      namespaceJson(QStringLiteral("general"), false),
                                                      namespaceJson(albumNamespaceName, false),
                                                      namespaceJson(QStringLiteral("meta"), false)}}}));
    m_server->answer("GET",
                     albumsUrl + QStringLiteral("/summer_trip"),
                     fakes::jsonResponse(200, fakes::albumJson(QStringLiteral("summer_trip"), 1, 9, lastChanged)));
    m_server->answerWith("POST", albumsUrl, [](const HttpRequest& request) {
        const QString tag = QJsonDocument::fromJson(request.body).object().value(QStringLiteral("tag")).toString();
        return fakes::jsonResponse(201, fakes::albumJson(tag, 0, 0, lastChanged));
    });
    m_namespaces = std::make_unique<Namespaces>(m_connection.get());
    m_editor = std::make_unique<TagEditor>(m_connection.get(), m_namespaces.get());
    m_editor->setMedia(beachPhoto());
    m_editor->startEditing();
    QTRY_VERIFY(!rowOf(*m_editor, albumNamespaceName).isEmpty());
}

// The fake server answers at once, so the namespaces and known values are in when this returns.
void TestTagEditor::startEditingTheBeachPhoto()
{
    m_editor->setMedia(beachPhoto());
    m_editor->startEditing();
    QVERIFY(m_editor->isEditing());
    QTRY_VERIFY(!rowOf(*m_editor, QStringLiteral("weather")).isEmpty());
}

void TestTagEditor::startEditingWithAutomaticTags(const QStringList& tags, const QStringList& autoTags)
{
    server_client::Media photo = beachPhoto();
    photo.tags = tags;
    photo.autoTags = autoTags;
    m_editor->setMedia(photo);
    m_editor->startEditing();
    QTRY_VERIFY(!rowOf(*m_editor, QStringLiteral("weather")).isEmpty());
}

void TestTagEditor::needsALibraryImage()
{
    m_editor->setMedia(std::nullopt);  // e.g. a local file

    m_editor->startEditing();

    QVERIFY(!m_editor->canEdit());
    QVERIFY(!m_editor->isEditing());
    QCOMPARE(m_editor->namespaceRows()->rowCount(), 0);
}

// For the tag pane: the namespaces the image has tags in, in the server's order
void TestTagEditor::showsTheImagesTagsByNamespace()
{
    m_editor->setMedia(beachPhoto());

    QTRY_COMPARE(namespacesShown(*m_editor),
                 QStringList({QStringLiteral("category"), QStringLiteral("general"), QStringLiteral("meta")}));
    QVERIFY(!m_editor->isEditing());
    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("general:summer")), TagEditor::Change::Kept);
}

// Those only the server sets come after the user's, wherever the server lists them.
void TestTagEditor::putsTheServersOwnNamespacesLast()
{
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/namespaces"),
                     fakes::jsonResponse(200,
                                         {{QStringLiteral("items"),
                                           QJsonArray{namespaceJson(QStringLiteral("meta"), false),
                                                      namespaceJson(QStringLiteral("general"), false),
                                                      namespaceJson(QStringLiteral("category"), true)}}}));
    m_namespaces = std::make_unique<Namespaces>(m_connection.get());
    m_editor = std::make_unique<TagEditor>(m_connection.get(), m_namespaces.get());

    m_editor->setMedia(beachPhoto());

    QTRY_COMPARE(namespacesShown(*m_editor),
                 QStringList({QStringLiteral("general"), QStringLiteral("category"), QStringLiteral("meta")}));
}

// The order: users' namespaces, Copyright, Meta; the server lists copyright after meta.
void TestTagEditor::showsTheOwnersBeforeTheFilesData()
{
    useServerWithCopyrightNamespace();
    server_client::Media photo = beachPhoto();
    photo.tags.append({QStringLiteral("general:hero@sample_studio"), QStringLiteral("copyright:sample_studio")});
    const QStringList order{
        QStringLiteral("category"), QStringLiteral("general"), QStringLiteral("copyright"), QStringLiteral("meta")};

    m_editor->setMedia(photo);
    QTRY_COMPARE(namespacesShown(*m_editor), order);
    m_editor->startEditing();

    QTRY_COMPARE(namespacesShown(*m_editor), order);
    QVERIFY(rowOf(*m_editor, QStringLiteral("copyright")).value(QStringLiteral("editable")).toBool());
}

// e.g. one added on the server since the list was read: still shown, before meta
void TestTagEditor::showsANamespaceTheServerHasNotListed()
{
    server_client::Media image = beachPhoto();
    image.tags.append(QStringLiteral("mood:calm"));

    m_editor->setMedia(image);

    QTRY_COMPARE(
        namespacesShown(*m_editor),
        QStringList(
            {QStringLiteral("category"), QStringLiteral("general"), QStringLiteral("mood"), QStringLiteral("meta")}));
}

void TestTagEditor::showsEachTagsImageCountOnceKnown()
{
    m_server->holdAnswers = true;
    m_editor->setMedia(beachPhoto());
    QTRY_COMPARE(m_server->requestsTo("GET", countsUrl).size(), 1);
    QCOMPARE(countShown(*m_editor, QStringLiteral("general:summer")), -1);  // the names come first

    m_server->releaseAnswers();

    QTRY_COMPARE(countShown(*m_editor, QStringLiteral("general:summer")), 412);
    QCOMPARE(countShown(*m_editor, QStringLiteral("meta:jpeg")), 9800);
}

// Stepping back to an image shows its counts at once.
void TestTagEditor::asksForTheCountsOncePerImage()
{
    m_editor->setMedia(beachPhoto());
    QTRY_COMPARE(countShown(*m_editor, QStringLiteral("category:photo")), 1200);
    server_client::Media another = beachPhoto();
    another.id = 6;
    m_editor->setMedia(another);

    m_editor->setMedia(beachPhoto());

    QCOMPARE(countShown(*m_editor, QStringLiteral("category:photo")), 1200);
    QCOMPARE(m_server->requestsTo("GET", countsUrl).size(), 1);
}

// A tag added or removed changes the counts.
void TestTagEditor::asksForNewCountsAfterASave()
{
    m_editor->setMedia(beachPhoto());
    QTRY_COMPARE(m_server->requestsTo("GET", countsUrl).size(), 1);
    m_editor->startEditing();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));

    m_editor->save();

    QTRY_VERIFY(!m_editor->isEditing());
    QTRY_COMPARE(m_server->requestsTo("GET", countsUrl).size(), 2);
}

// The image's own tags keep their counts; an added one has none yet.
void TestTagEditor::keepsTheCountsWhileEditing()
{
    m_editor->setMedia(beachPhoto());
    QTRY_COMPARE(countShown(*m_editor, QStringLiteral("general:summer")), 412);

    startEditingTheBeachPhoto();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));

    QCOMPARE(countShown(*m_editor, QStringLiteral("general:summer")), 412);
    QCOMPARE(countShown(*m_editor, QStringLiteral("meta:jpeg")), 9800);
    QCOMPARE(countShown(*m_editor, QStringLiteral("general:sunset")), -1);
}

// Also namespaces the image has no tag in, in the server's order; meta, whose tags the server sets, last and without
// controls
void TestTagEditor::showsARowPerNamespace()
{
    startEditingTheBeachPhoto();

    const QAbstractListModel* rows = m_editor->namespaceRows();
    QStringList namespaces;
    for (int row = 0; row < rows->rowCount(); ++row)
    {
        namespaces.append(rows->index(row).data(rows->roleNames().key("namespaceName")).toString());
    }

    QCOMPARE(namespaces,
             QStringList({QStringLiteral("category"),
                          QStringLiteral("author"),
                          QStringLiteral("rating"),
                          QStringLiteral("general"),
                          QStringLiteral("weather"),
                          QStringLiteral("meta")}));
    QVERIFY(rowOf(*m_editor, QStringLiteral("general")).value(QStringLiteral("editable")).toBool());
    QVERIFY(!rowOf(*m_editor, QStringLiteral("meta")).value(QStringLiteral("editable")).toBool());
    QCOMPARE(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("value")).toString(),
             QStringLiteral("photo"));
    QVERIFY(rowOf(*m_editor, QStringLiteral("author")).value(QStringLiteral("tags")).toList().isEmpty());
}

void TestTagEditor::collectsChangesUntilSaved()
{
    startEditingTheBeachPhoto();

    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach")));
    QVERIFY(m_editor->removeTag(QStringLiteral("general:summer")));

    QVERIFY(m_editor->hasChanges());
    QVERIFY(m_server->requestsTo("POST", tagChangesUrl).isEmpty());
    const QHash<QString, TagEditor::Change> shown = changesShown(*m_editor);
    QCOMPARE(shown.value(QStringLiteral("category:photo")), TagEditor::Change::Kept);
    QCOMPARE(shown.value(QStringLiteral("general:beach")), TagEditor::Change::Added);
    QCOMPARE(shown.value(QStringLiteral("general:summer")), TagEditor::Change::Removed);
}

void TestTagEditor::savesAllChangesInOnePatch()
{
    startEditingTheBeachPhoto();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));
    m_editor->removeTag(QStringLiteral("general:summer"));
    QSignalSpy saved(m_editor.get(), &TagEditor::saved);

    m_editor->save();

    QTRY_COMPARE(saved.count(), 1);
    const QList<HttpRequest> patches = m_server->requestsTo("POST", tagChangesUrl);
    QCOMPARE(patches.size(), 1);
    const QJsonObject body = QJsonDocument::fromJson(patches.first().body).object();
    QCOMPARE(body.value(QStringLiteral("add_tags")).toArray(), QJsonArray{QStringLiteral("general:sunset")});
    QCOMPARE(body.value(QStringLiteral("remove_tags")).toArray(), QJsonArray{QStringLiteral("general:summer")});
    const auto image = saved.first().first().value<server_client::Media>();
    QCOMPARE(image.tags, QStringList({QStringLiteral("category:photo"), QStringLiteral("general:sunset")}));
    QVERIFY(!m_editor->isEditing());
    QVERIFY(!m_editor->hasChanges());
}

void TestTagEditor::cancelDropsTheChanges()
{
    startEditingTheBeachPhoto();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach"));

    m_editor->cancel();

    QVERIFY(!m_editor->isEditing());
    QVERIFY(!m_editor->hasChanges());
    QVERIFY(m_server->requestsTo("POST", tagChangesUrl).isEmpty());
}

// The namespace is the row's: no prefix needed, and a ':' is part of the name.
void TestTagEditor::tidiesTypedNames()
{
    startEditingTheBeachPhoto();

    m_editor->addTag(QStringLiteral("author"), QStringLiteral(" Sample Artist "));
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("artist:example"));

    const QHash<QString, TagEditor::Change> shown = changesShown(*m_editor);
    QCOMPARE(shown.value(QStringLiteral("author:sample_artist")), TagEditor::Change::Added);
    QCOMPARE(shown.value(QStringLiteral("general:artist:example")), TagEditor::Change::Added);
}

void TestTagEditor::refusesAnInvalidName()
{
    startEditingTheBeachPhoto();

    QVERIFY(!m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach,sand")));

    QVERIFY(!m_editor->errorMessage().isEmpty());
    QVERIFY(!m_editor->hasChanges());
}

void TestTagEditor::announcesEachMessage()
{
    startEditingTheBeachPhoto();
    QSignalSpy messages(m_editor.get(), &TagEditor::errorMessageChanged);

    m_editor->addTag(QStringLiteral("general"), QStringLiteral("a|b"));
    QCOMPARE(messages.size(), 1);
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("a|b"));
    QCOMPARE(messages.size(), 1);  // the same one

    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));
    QCOMPARE(messages.size(), 2);  // none any more
    QVERIFY(m_editor->errorMessage().isEmpty());
}

// They were for what was typed, and its field is empty now.
void TestTagEditor::dropsTheSuggestionsOfAnAddedName()
{
    startEditingTheBeachPhoto();
    m_editor->setTypedName(QStringLiteral("category"), QStringLiteral("art"));
    QTRY_VERIFY(m_editor->suggestions()->rowCount() > 0);

    QVERIFY(m_editor->addTag(QStringLiteral("category"), QStringLiteral("artwork")));

    QCOMPARE(m_editor->suggestions()->rowCount(), 0);
}

void TestTagEditor::addsAnOwnedTag()
{
    startEditingTheBeachPhoto();

    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("Hero@Sample Studio")));

    const QVariantMap entry = entryOf(*m_editor, QStringLiteral("general:hero@sample_studio"));
    QCOMPARE(entry.value(QStringLiteral("name")).toString(), QStringLiteral("hero"));
    QCOMPARE(entry.value(QStringLiteral("owner")).toString(), QStringLiteral("sample_studio"));
    QCOMPARE(entryOf(*m_editor, QStringLiteral("general:summer")).value(QStringLiteral("owner")).toString(), QString());
}

// Shown and while editing, also in the server's own namespaces; a tag being added is never automatic.
void TestTagEditor::marksTheAutomaticTags()
{
    useServerWithCopyrightNamespace();
    server_client::Media photo = beachPhoto();
    photo.tags.append({QStringLiteral("general:hero@sample_studio"), QStringLiteral("copyright:sample_studio")});
    photo.autoTags = {QStringLiteral("general:summer"),
                      QStringLiteral("general:hero@sample_studio"),
                      QStringLiteral("copyright:sample_studio")};

    m_editor->setMedia(photo);
    QTRY_VERIFY(!entryOf(*m_editor, QStringLiteral("general:summer")).isEmpty());
    QVERIFY(isMarked(*m_editor, QStringLiteral("general:summer")));
    QVERIFY(isMarked(*m_editor, QStringLiteral("copyright:sample_studio")));
    QVERIFY(!isMarked(*m_editor, QStringLiteral("category:photo")));
    QVERIFY(!isMarked(*m_editor, QStringLiteral("meta:jpeg")));

    m_editor->startEditing();
    QTRY_VERIFY(!rowOf(*m_editor, QStringLiteral("copyright")).isEmpty());
    QVERIFY(isMarked(*m_editor, QStringLiteral("general:summer")));
    QVERIFY(isMarked(*m_editor, QStringLiteral("copyright:sample_studio")));
    QVERIFY(!isMarked(*m_editor, QStringLiteral("category:photo")));

    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach")));
    QVERIFY(m_editor->removeTag(QStringLiteral("general:summer")));
    QVERIFY(!isMarked(*m_editor, QStringLiteral("general:beach")));
    QVERIFY(isMarked(*m_editor, QStringLiteral("general:summer")));  // struck out, still the tagger's
}

// The mark goes at once; nothing is sent before Save.
void TestTagEditor::keepsAnAutomaticTagUntilPressedAgain()
{
    startEditingWithAutomaticTags(beachPhoto().tags, {summer});

    QVERIFY(m_editor->setKept(summer, true));
    QVERIFY(!isMarked(*m_editor, summer));
    QVERIFY(isBeingKept(*m_editor, summer));
    QVERIFY(m_editor->hasChanges());

    QVERIFY(m_editor->setKept(summer, false));
    QVERIFY(isMarked(*m_editor, summer));
    QVERIFY(!isBeingKept(*m_editor, summer));
    QVERIFY(!m_editor->hasChanges());
    QVERIFY(m_server->requestsTo("POST", tagChangesUrl).isEmpty());
}

void TestTagEditor::keepsOnlyAutomaticTags()
{
    startEditingWithAutomaticTags(beachPhoto().tags, {summer});

    QVERIFY(!m_editor->setKept(QStringLiteral("category:photo"), true));
    QVERIFY(!m_editor->setKept(QStringLiteral("general:unknown"), true));
    QVERIFY(!m_editor->hasChanges());
}

void TestTagEditor::keepsNothingWhileNotEditingOrSaving()
{
    server_client::Media photo = beachPhoto();
    photo.autoTags = {summer};
    m_editor->setMedia(photo);
    QVERIFY(!m_editor->setKept(summer, true));

    m_editor->startEditing();
    QTRY_VERIFY(!rowOf(*m_editor, QStringLiteral("weather")).isEmpty());
    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset")));
    m_server->holdAnswers = true;
    m_editor->save();
    QVERIFY(m_editor->isBusy());

    QVERIFY(!m_editor->setKept(summer, true));
    QVERIFY(isMarked(*m_editor, summer));
    m_server->releaseAnswers();
}

void TestTagEditor::keepAndRemoveExcludeEachOther()
{
    startEditingWithAutomaticTags(beachPhoto().tags, {summer});
    QVERIFY(m_editor->setKept(summer, true));

    QVERIFY(m_editor->removeTag(summer));
    QCOMPARE(entryOf(*m_editor, summer).value(QStringLiteral("change")).toInt(), int(TagRowsEditor::Change::Removed));
    QVERIFY(!isBeingKept(*m_editor, summer));

    QVERIFY(m_editor->setKept(summer, true));  // back, and kept
    QCOMPARE(entryOf(*m_editor, summer).value(QStringLiteral("change")).toInt(), int(TagRowsEditor::Change::Kept));
    QVERIFY(isBeingKept(*m_editor, summer));
}

// Before, the app ignored it: "the item has it already"
void TestTagEditor::typingAnAutomaticTagKeepsIt()
{
    startEditingWithAutomaticTags(beachPhoto().tags, {summer});
    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("Summer"));

    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("Summer")));

    QVERIFY(isBeingKept(*m_editor, summer));
    QVERIFY(m_editor->typedName(QStringLiteral("general")).isEmpty());
}

// The server makes an automatic tag the user adds again a kept one.
void TestTagEditor::savesTheKeptTagsWithTheAdditions()
{
    startEditingWithAutomaticTags(beachPhoto().tags, {summer});
    QVERIFY(m_editor->setKept(summer, true));
    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset")));
    QSignalSpy saved(m_editor.get(), &TagEditor::saved);

    m_editor->save();

    QTRY_COMPARE(saved.count(), 1);
    const QJsonObject body = QJsonDocument::fromJson(m_server->requestsTo("POST", tagChangesUrl).first().body).object();
    QCOMPARE(body.value(QStringLiteral("add_tags")).toArray(), QJsonArray({QStringLiteral("general:sunset"), summer}));
    QCOMPARE(body.value(QStringLiteral("remove_tags")).toArray(), QJsonArray());
    QVERIFY(!m_editor->hasChanges());
}

void TestTagEditor::cancelDropsWhatWasKept()
{
    startEditingWithAutomaticTags(beachPhoto().tags, {summer});
    QVERIFY(m_editor->setKept(summer, true));

    m_editor->cancel();
    m_editor->startEditing();

    QVERIFY(!m_editor->hasChanges());
    QVERIFY(isMarked(*m_editor, summer));
    QVERIFY(m_server->requestsTo("POST", tagChangesUrl).isEmpty());
}

// The server lists a copyright tag as automatic while every tag of its owner is.
// With general:hero@sample_studio and copyright:sample_studio, both automatic
void TestTagEditor::startEditingWithAnOwnedAutomaticTag()
{
    useServerWithCopyrightNamespace();
    const QString hero = QStringLiteral("general:hero@sample_studio");
    const QString copyright = QStringLiteral("copyright:sample_studio");
    server_client::Media photo = beachPhoto();
    photo.tags.append({hero, copyright});
    photo.autoTags = {hero, copyright};
    m_editor->setMedia(photo);
    m_editor->startEditing();
    QTRY_VERIFY(!rowOf(*m_editor, QStringLiteral("copyright")).isEmpty());
    QVERIFY(isMarked(*m_editor, copyright));
}

void TestTagEditor::keepingAnOwnedTagTakesTheMarkOffItsCopyrightTag()
{
    startEditingWithAnOwnedAutomaticTag();
    const QString copyright = QStringLiteral("copyright:sample_studio");

    QVERIFY(m_editor->setKept(QStringLiteral("general:hero@sample_studio"), true));

    QVERIFY(!isMarked(*m_editor, copyright));
    QVERIFY(m_editor->setKept(copyright, true));  // on its own too: then it stays when the owner's tag goes
    QVERIFY(fakes::isBeingKept(*m_editor, copyright));
}

// The server would no longer list it as automatic.
void TestTagEditor::addingATagOfTheSameOwnerTakesTheMarkOffItsCopyrightTag()
{
    startEditingWithAnOwnedAutomaticTag();

    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("villain@sample_studio")));
    QVERIFY(!isMarked(*m_editor, QStringLiteral("copyright:sample_studio")));

    QVERIFY(m_editor->removeTag(QStringLiteral("general:villain@sample_studio")));
    QVERIFY(isMarked(*m_editor, QStringLiteral("copyright:sample_studio")));
}

// The game belongs to the studio: a tag of the game kept is someone's tag of the studio too, as the server counts it.
void TestTagEditor::keepingAGamesTagTakesTheMarkOffItsStudio()
{
    useServerWithCopyrightNamespace();
    const QString hero = QStringLiteral("general:hero@sample_game");
    const QString game = QStringLiteral("copyright:sample_game@sample_studio");
    const QString studio = QStringLiteral("copyright:sample_studio");
    server_client::Media photo = beachPhoto();
    photo.tags.append({hero, game, studio});
    photo.autoTags = {hero, game, studio};
    m_editor->setMedia(photo);
    m_editor->startEditing();
    QTRY_VERIFY(!rowOf(*m_editor, QStringLiteral("copyright")).isEmpty());
    QVERIFY(isMarked(*m_editor, studio));

    QVERIFY(m_editor->setKept(hero, true));

    QVERIFY(!isMarked(*m_editor, game));
    QVERIFY(!isMarked(*m_editor, studio));
    QVERIFY(!fakes::entryOf(*m_editor, game).value(QStringLiteral("removable")).toBool());  // the hero holds both
    QVERIFY(!fakes::entryOf(*m_editor, studio).value(QStringLiteral("removable")).toBool());
}

// The server would put it back.
void TestTagEditor::aCopyrightTagCannotGoBeforeItsOwnersTags()
{
    startEditingWithAnOwnedAutomaticTag();
    const QString hero = QStringLiteral("general:hero@sample_studio");
    const QString copyright = QStringLiteral("copyright:sample_studio");
    const auto isRemovable = [this](const QString& tag) {
        return entryOf(*m_editor, tag).value(QStringLiteral("removable")).toBool();
    };
    QVERIFY(isRemovable(hero));
    QVERIFY(!isRemovable(copyright));
    QVERIFY(!m_editor->removeTag(copyright));
    QVERIFY(!m_editor->hasChanges());

    QVERIFY(m_editor->removeTag(hero));
    QVERIFY(isRemovable(copyright));
    QVERIFY(m_editor->removeTag(copyright));
    QCOMPARE(changesShown(*m_editor).value(copyright), TagEditor::Change::Removed);

    // With one of the owner's tags back, it stays whatever was marked before.
    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("villain@sample_studio")));
    QCOMPARE(changesShown(*m_editor).value(copyright), TagEditor::Change::Kept);
    QVERIFY(!isRemovable(copyright));
}

void TestTagEditor::aCopyrightTagWithoutOwnedTagsCanGo()
{
    useServerWithCopyrightNamespace();
    const QString copyright = QStringLiteral("copyright:sample_studio");
    server_client::Media photo = beachPhoto();
    photo.tags.append({copyright, QStringLiteral("general:hero@another_studio")});
    m_editor->setMedia(photo);
    m_editor->startEditing();
    QTRY_VERIFY(!rowOf(*m_editor, QStringLiteral("copyright")).isEmpty());

    QVERIFY(m_editor->addTag(QStringLiteral("copyright"), QStringLiteral("Third Studio")));
    QVERIFY(m_editor->removeTag(copyright));

    QCOMPARE(changesShown(*m_editor).value(copyright), TagEditor::Change::Removed);
    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("copyright:third_studio")), TagEditor::Change::Added);
}

void TestTagEditor::aValueReplacedIsNotKept()
{
    const QString rating = QStringLiteral("rating:public");
    startEditingWithAutomaticTags(beachPhoto().tags + QStringList{rating}, {rating});
    QVERIFY(m_editor->setKept(rating, true));

    QVERIFY(m_editor->setSingleValue(QStringLiteral("rating"), QStringLiteral("private")));
    QSignalSpy saved(m_editor.get(), &TagEditor::saved);
    m_editor->save();

    QTRY_COMPARE(saved.count(), 1);
    const QJsonObject body = QJsonDocument::fromJson(m_server->requestsTo("POST", tagChangesUrl).first().body).object();
    QCOMPARE(body.value(QStringLiteral("add_tags")).toArray(), QJsonArray{QStringLiteral("rating:private")});
}

// An undo: only Keep makes it the user's
void TestTagEditor::anAutomaticValueChosenAgainComesBackAutomatic()
{
    const QString rating = QStringLiteral("rating:public");
    startEditingWithAutomaticTags(beachPhoto().tags + QStringList{rating}, {rating});

    for (const QString& other : {QStringLiteral("private"), QString()})  // another value, and none
    {
        QVERIFY(m_editor->setSingleValue(QStringLiteral("rating"), other));
        QVERIFY(m_editor->setSingleValue(QStringLiteral("rating"), QStringLiteral("public")));

        QCOMPARE(rowOf(*m_editor, QStringLiteral("rating")).value(QStringLiteral("value")).toString(),
                 QStringLiteral("public"));
        QVERIFY(isMarked(*m_editor, rating));
        QVERIFY(!m_editor->hasChanges());
    }
}

// The dropdown sends the value chosen also when it is the one shown.
void TestTagEditor::choosingTheAutomaticValueItHasChangesNothing()
{
    const QString rating = QStringLiteral("rating:public");
    startEditingWithAutomaticTags(beachPhoto().tags + QStringList{rating}, {rating});

    QVERIFY(m_editor->setSingleValue(QStringLiteral("rating"), QStringLiteral("public")));
    QVERIFY(isMarked(*m_editor, rating));
    QVERIFY(!m_editor->hasChanges());

    QVERIFY(m_editor->setKept(rating, true));  // and once kept, it stays kept
    QVERIFY(m_editor->setSingleValue(QStringLiteral("rating"), QStringLiteral("public")));
    QVERIFY(isBeingKept(*m_editor, rating));
}

// A value with an owner stays that value, not the one of its name alone.
void TestTagEditor::keepsTheOwnerOfAOneTagValue()
{
    startEditingTheBeachPhoto();

    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("Screenshot@Sample Studio")));

    const QVariantMap category = rowOf(*m_editor, QStringLiteral("category"));
    QCOMPARE(category.value(QStringLiteral("value")).toString(), QStringLiteral("screenshot@sample_studio"));
    QVERIFY(
        category.value(QStringLiteral("options")).toStringList().contains(QStringLiteral("screenshot@sample_studio")));
    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("category:screenshot@sample_studio")),
             TagEditor::Change::Added);
}

void TestTagEditor::dropsAnAddedTagWhenRemoved()
{
    startEditingTheBeachPhoto();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach"));

    m_editor->removeTag(QStringLiteral("general:beach"));

    QVERIFY(!changesShown(*m_editor).contains(QStringLiteral("general:beach")));
    QVERIFY(!m_editor->hasChanges());
}

void TestTagEditor::setsTheValueOfAOneTagNamespace()
{
    startEditingTheBeachPhoto();

    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("artwork")));
    QVariantMap category = rowOf(*m_editor, QStringLiteral("category"));
    QCOMPARE(category.value(QStringLiteral("value")).toString(), QStringLiteral("artwork"));
    QVERIFY(category.value(QStringLiteral("changed")).toBool());
    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("category:photo")), TagEditor::Change::Removed);

    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("photo")));  // back to the image's
    category = rowOf(*m_editor, QStringLiteral("category"));
    QCOMPARE(category.value(QStringLiteral("value")).toString(), QStringLiteral("photo"));
    QVERIFY(!category.value(QStringLiteral("changed")).toBool());
    QVERIFY(!m_editor->hasChanges());
}

void TestTagEditor::setsNoValue()
{
    startEditingTheBeachPhoto();

    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QString()));

    QVERIFY(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("value")).toString().isEmpty());
    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("category:photo")), TagEditor::Change::Removed);
}

void TestTagEditor::keepsTheImagesOwnValue()
{
    startEditingTheBeachPhoto();
    m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("artwork"));

    m_editor->keepValue(QStringLiteral("category"));

    QCOMPARE(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("value")).toString(),
             QStringLiteral("photo"));
    QVERIFY(!m_editor->hasChanges());
}

void TestTagEditor::offersTheAllowedRatings()
{
    startEditingTheBeachPhoto();

    const QVariantMap rating = rowOf(*m_editor, QStringLiteral("rating"));

    QVERIFY(rating.value(QStringLiteral("fixedValues")).toBool());
    QCOMPARE(rating.value(QStringLiteral("options")).toStringList(),
             QStringList({QStringLiteral("public"), QStringLiteral("private")}));
}

void TestTagEditor::refusesAValueThatIsNotAllowed()
{
    startEditingTheBeachPhoto();

    QVERIFY(!m_editor->setSingleValue(QStringLiteral("rating"), QStringLiteral("maybe")));

    QVERIFY(m_editor->errorMessage().contains(QStringLiteral("public, private")));
}

void TestTagEditor::offersTheKnownValuesOfAOneTagNamespace()
{
    startEditingTheBeachPhoto();

    QTRY_COMPARE(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("options")).toStringList(),
                 QStringList({QStringLiteral("photo"), QStringLiteral("artwork")}));
    QVERIFY(!rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("fixedValues")).toBool());
    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("screenshot")));
}

// Another account sees other values, e.g. not those an admin restricted for it: never the last account's.
void TestTagEditor::asksAgainForTheNextLogin()
{
    startEditingTheBeachPhoto();
    QTRY_COMPARE(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("options")).toStringList(),
                 QStringList({QStringLiteral("photo"), QStringLiteral("artwork")}));
    m_editor->cancel();
    m_server->answerWith("GET", serverUrl + QStringLiteral("/api/v1/tags"), [](const HttpRequest&) {
        return fakes::jsonResponse(200,
                                   {{QStringLiteral("items"),
                                     QJsonArray{QJsonObject{{QStringLiteral("tag"), QStringLiteral("category:photo")},
                                                            {QStringLiteral("media_count"), 9}}}}});
    });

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
    QTRY_COMPARE(m_connection->state(), connection::Connection::State::LoggedIn);
    startEditingTheBeachPhoto();

    QTRY_COMPARE(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("options")).toStringList(),
                 QStringList({QStringLiteral("photo")}));
    QCOMPARE(m_server->requestsTo("GET", countsUrl).size(), 2);  // also the same image's counts
}

// A custom namespace gets an add field even if it holds one tag; a new tag replaces the one there.
void TestTagEditor::givesACustomNamespaceNoDropdown()
{
    startEditingTheBeachPhoto();

    QVERIFY(!rowOf(*m_editor, QStringLiteral("weather")).value(QStringLiteral("dropdown")).toBool());
    QVERIFY(rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("dropdown")).toBool());
    QVERIFY(!rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("mandatory")).toBool());
    QVERIFY(rowOf(*m_editor, QStringLiteral("rating")).value(QStringLiteral("mandatory")).toBool());
    m_editor->addTag(QStringLiteral("weather"), QStringLiteral("rain"));
    m_editor->addTag(QStringLiteral("weather"), QStringLiteral("sun"));

    QVERIFY(!changesShown(*m_editor).contains(QStringLiteral("weather:rain")));
    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("weather:sun")), TagEditor::Change::Added);
    for (const HttpRequest& request : m_server->requestsTo("GET", serverUrl + QStringLiteral("/api/v1/tags")))
    {
        QVERIFY(QUrlQuery(request.url).queryItemValue(QStringLiteral("namespace")) != QLatin1String("weather"));
    }
}

void TestTagEditor::changesNothingOutsideEditingOrWhileSaving()
{
    const QString general = QStringLiteral("general");
    m_editor->setMedia(beachPhoto());
    QVERIFY(!m_editor->addTag(general, QStringLiteral("sunset")));
    QVERIFY(!m_editor->removeTag(summer));
    QVERIFY(!m_editor->hasChanges());

    startEditingTheBeachPhoto();
    QVERIFY(m_editor->addTag(general, QStringLiteral("sunset")));
    m_server->holdAnswers = true;
    m_editor->save();
    QVERIFY(m_editor->isBusy());

    QVERIFY(!m_editor->addTag(general, QStringLiteral("rain")));
    QVERIFY(!m_editor->removeTag(summer));
    m_editor->keepValue(general);

    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("general:sunset")), TagEditor::Change::Added);
    QCOMPARE(changesShown(*m_editor).value(summer), TagEditor::Change::Kept);
    m_server->releaseAnswers();
}

void TestTagEditor::removesOnlyATagThatIsThere()
{
    startEditingTheBeachPhoto();

    QVERIFY(!m_editor->removeTag(QStringLiteral("general:sunset")));
    QVERIFY(!m_editor->hasChanges());
    QVERIFY(m_editor->removeTag(summer));
    QVERIFY(!m_editor->removeTag(summer));  // removed already
}

void TestTagEditor::keepsTheValueAfterChoosingNone()
{
    startEditingTheBeachPhoto();
    QSignalSpy hasChanges(m_editor.get(), &TagEditor::hasChangesChanged);
    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), {}));
    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("category:photo")), TagEditor::Change::Removed);
    QCOMPARE(hasChanges.count(), 1);

    m_editor->keepValue(QStringLiteral("category"));

    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("category:photo")), TagEditor::Change::Kept);
    QVERIFY(!m_editor->hasChanges());
    QCOMPARE(hasChanges.count(), 2);
}

void TestTagEditor::suggestsNoTagTheItemHasAfterTheChanges()
{
    m_server->answerWith("GET", serverUrl + QStringLiteral("/api/v1/tags"), [](const HttpRequest&) {
        const QJsonArray items{
            QJsonObject{{QStringLiteral("tag"), summer}, {QStringLiteral("media_count"), 9}},
            QJsonObject{{QStringLiteral("tag"), QStringLiteral("general:sunset")}, {QStringLiteral("media_count"), 4}}};
        return fakes::jsonResponse(200, {{QStringLiteral("items"), items}});
    });
    startEditingTheBeachPhoto();
    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("su"));
    QTRY_COMPARE(m_editor->suggestions()->count(), 1);
    QCOMPARE(m_editor->suggestions()->tagAt(0), QStringLiteral("general:sunset"));

    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset")));
    QVERIFY(m_editor->removeTag(summer));
    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("sum"));

    QTRY_COMPARE(m_editor->suggestions()->tagAt(0), summer);
    QCOMPARE(m_editor->suggestions()->count(), 1);
}

// Typed, not added yet: going on would lose it as well.
void TestTagEditor::countsATypedNameAsAChange()
{
    startEditingTheBeachPhoto();
    QSignalSpy hasChangesChanged(m_editor.get(), &TagEditor::hasChangesChanged);

    m_editor->setTypedName(QStringLiteral("author"), QStringLiteral("example"));

    QVERIFY(m_editor->hasChanges());
    QCOMPARE(hasChangesChanged.count(), 1);
    QCOMPARE(m_editor->suggestions()->namespaceName(), QStringLiteral("author"));
}

void TestTagEditor::savesTheTypedNamesToo()
{
    startEditingTheBeachPhoto();
    m_editor->removeTag(QStringLiteral("general:summer"));
    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("Sunset"));
    QSignalSpy saved(m_editor.get(), &TagEditor::saved);

    m_editor->save();

    QTRY_COMPARE(saved.count(), 1);
    const QJsonObject body = QJsonDocument::fromJson(m_server->requestsTo("POST", tagChangesUrl).first().body).object();
    QCOMPARE(body.value(QStringLiteral("add_tags")).toArray(), QJsonArray{QStringLiteral("general:sunset")});
    QVERIFY(m_editor->typedName(QStringLiteral("general")).isEmpty());
}

void TestTagEditor::doesNotSaveARefusedTypedName()
{
    startEditingTheBeachPhoto();
    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("beach,sand"));

    m_editor->save();

    QVERIFY(!m_editor->errorMessage().isEmpty());
    QVERIFY(m_editor->isEditing());
    QVERIFY(m_server->requestsTo("POST", tagChangesUrl).isEmpty());
    QCOMPARE(m_editor->typedName(QStringLiteral("general")), QStringLiteral("beach,sand"));  // to correct it
}

void TestTagEditor::cancelClearsTheTypedNames()
{
    startEditingTheBeachPhoto();
    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("beach"));
    QSignalSpy typedNamesChanged(m_editor.get(), &TagEditor::typedNamesChanged);

    m_editor->cancel();

    QVERIFY(m_editor->typedName(QStringLiteral("general")).isEmpty());
    QCOMPARE(typedNamesChanged.count(), 1);  // so the field empties
    QVERIFY(!m_editor->hasChanges());
}

// A field the user types in keeps its focus: its row stays, only its content changes.
void TestTagEditor::keepsTheRowsWhileTagsChange()
{
    startEditingTheBeachPhoto();
    QSignalSpy reset(m_editor->namespaceRows(), &QAbstractItemModel::modelReset);
    QSignalSpy dataChanged(m_editor->namespaceRows(), &QAbstractItemModel::dataChanged);

    m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach"));

    QCOMPARE(reset.count(), 0);
    QCOMPARE(dataChanged.count(), 1);  // only the general row
}

// e.g. a tag restricted for the user, which only the server knows
void TestTagEditor::keepsTheChangesWhenTheServerRefuses()
{
    m_server->answerWith("POST", tagChangesUrl, [](const HttpRequest&) {
        return fakes::jsonResponse(422,
                                   {{QStringLiteral("type"), QStringLiteral("about:blank")},
                                    {QStringLiteral("title"), QStringLiteral("Invalid tag")},
                                    {QStringLiteral("status"), 422},
                                    {QStringLiteral("detail"), QStringLiteral("This tag cannot be given.")},
                                    {QStringLiteral("code"), QStringLiteral("invalid_tag")},
                                    {QStringLiteral("tag"), QStringLiteral("general:beach")}});
    });
    startEditingTheBeachPhoto();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach"));

    m_editor->save();

    QTRY_COMPARE(m_editor->errorMessage(), QStringLiteral("Invalid tag. This tag cannot be given."));
    QVERIFY(!m_editor->isBusy());
    QVERIFY(m_editor->isEditing());
    QVERIFY(m_editor->hasChanges());
}

// Saved again, once the server takes it, it is still sent.
void TestTagEditor::keepsWhatWasKeptWhenTheServerRefuses()
{
    m_server->answerWith("POST", tagChangesUrl, [](const HttpRequest&) {
        return fakes::jsonResponse(500, {{QStringLiteral("title"), QStringLiteral("Server error")}});
    });
    startEditingWithAutomaticTags(beachPhoto().tags, {summer});
    QVERIFY(m_editor->setKept(summer, true));

    m_editor->save();

    QTRY_VERIFY(!m_editor->errorMessage().isEmpty());
    QVERIFY(m_editor->isEditing());
    QVERIFY(isBeingKept(*m_editor, summer));
    QVERIFY(m_editor->hasChanges());
    m_editor->save();
    QTRY_COMPARE(m_server->requestsTo("POST", tagChangesUrl).size(), 2);
    const QJsonObject body = QJsonDocument::fromJson(m_server->requestsTo("POST", tagChangesUrl).last().body).object();
    QCOMPARE(body.value(QStringLiteral("add_tags")).toArray(), QJsonArray{summer});
}

// Deleted elsewhere between the change and the server's answer: the answer lists no item.
void TestTagEditor::keepsTheChangesWhenTheItemIsGone()
{
    m_server->answerWith("POST", tagChangesUrl, [](const HttpRequest&) {
        return fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray()}});
    });
    startEditingTheBeachPhoto();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));
    QSignalSpy saved(m_editor.get(), &TagEditor::saved);

    m_editor->save();

    QTRY_COMPARE(m_editor->errorMessage(), QStringLiteral("This item is no longer in the library."));
    QVERIFY(!m_editor->isBusy());
    QVERIFY(m_editor->isEditing());
    QVERIFY(m_editor->hasChanges());
    QVERIFY(saved.isEmpty());
}

void TestTagEditor::anotherImageEndsEditing()
{
    startEditingTheBeachPhoto();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach"));
    server_client::Media another = beachPhoto();
    another.id = 6;

    m_editor->setMedia(another);

    QVERIFY(!m_editor->isEditing());
    QVERIFY(!m_editor->hasChanges());
}

// Only an album the server knows: it is asked first, so the tag comes a moment later.
void TestTagEditor::addsAnAlbumThatExists()
{
    useServerWithAlbums();
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("Summer Trip"));

    QVERIFY(!m_editor->addTag(albumNamespaceName, QStringLiteral("Summer Trip")));

    QTRY_COMPARE(changesShown(*m_editor).value(QStringLiteral("album:summer_trip")), TagEditor::Change::Added);
    QCOMPARE(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/summer_trip")).size(), 1);
    QVERIFY(m_editor->typedName(albumNamespaceName).isEmpty());
    QVERIFY(m_editor->errorMessage().isEmpty());
}

// What is typed stays, to fix.
void TestTagEditor::refusesAnAlbumThatDoesNotExist()
{
    useServerWithAlbums();
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("garden"));

    m_editor->addTag(albumNamespaceName, QStringLiteral("garden"));

    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));
    QVERIFY(!changesShown(*m_editor).contains(QStringLiteral("album:garden")));
    QCOMPARE(m_editor->typedName(albumNamespaceName), QStringLiteral("garden"));
}

// Added a second time, it is still unknown, unless it was made elsewhere since.
void TestTagEditor::asksAgainForAnUnknownAlbum()
{
    useServerWithAlbums();
    m_editor->addTag(albumNamespaceName, QStringLiteral("garden"));
    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));

    QVERIFY(!m_editor->addTag(albumNamespaceName, QStringLiteral("garden")));

    QTRY_COMPARE(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/garden")).size(), 2);
    QVERIFY(!changesShown(*m_editor).contains(QStringLiteral("album:garden")));
}

// A suggestion chosen, then more typed before the answer: what is typed now is what the user wants.
void TestTagEditor::dropsTheAnswerOnceTheUserTypedOn()
{
    useServerWithAlbums();
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("sum"));
    m_server->holdAnswers = true;
    m_editor->addTag(albumNamespaceName, QStringLiteral("summer_trip"));
    QTRY_COMPARE(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/summer_trip")).size(), 1);

    m_editor->setTypedName(albumNamespaceName, QStringLiteral("summit"));
    m_server->releaseAnswers();

    QTest::qWait(50);
    QVERIFY(!changesShown(*m_editor).contains(QStringLiteral("album:summer_trip")));
    QCOMPARE(m_editor->typedName(albumNamespaceName), QStringLiteral("summit"));
    QVERIFY(m_editor->errorMessage().isEmpty());
}

void TestTagEditor::savesATypedAlbumOnceItIsKnown()
{
    useServerWithAlbums();
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("summer trip"));
    QSignalSpy saved(m_editor.get(), &TagEditor::saved);
    m_server->holdAnswers = true;

    m_editor->save();

    QVERIFY(m_editor->isBusy());  // asking the server
    QTRY_COMPARE(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/summer_trip")).size(), 1);
    m_server->holdAnswers = false;
    m_server->releaseAnswers();
    QTRY_COMPARE(saved.count(), 1);
    const QList<HttpRequest> changes = m_server->requestsTo("POST", tagChangesUrl);
    QCOMPARE(changes.size(), 1);
    QCOMPARE(QJsonDocument::fromJson(changes.first().body).object().value(QStringLiteral("add_tags")).toArray(),
             QJsonArray{QStringLiteral("album:summer_trip")});
}

void TestTagEditor::savesNothingWithATypedAlbumThatDoesNotExist()
{
    useServerWithAlbums();
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("garden"));

    m_editor->save();

    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));
    QVERIFY(!m_editor->isBusy());
    QVERIFY(m_editor->isEditing());
    QVERIFY(m_server->requestsTo("POST", tagChangesUrl).isEmpty());
}

// The server would make an album for the new tag by itself, without the name and category.
void TestTagEditor::makesANewAlbumBeforeTheChanges()
{
    useServerWithAlbums();

    QVERIFY(m_editor->addNewAlbum(QStringLiteral("garden"), QStringLiteral(" Garden 2026 "), QStringLiteral("comic")));

    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("album:garden")), TagEditor::Change::Added);
    QVERIFY(m_server->requestsTo("POST", albumsUrl).isEmpty());  // only when saved
    QSignalSpy saved(m_editor.get(), &TagEditor::saved);
    m_editor->save();
    QTRY_COMPARE(saved.count(), 1);
    QStringList order;
    for (const HttpRequest& request : m_server->requests)
    {
        order.append(QString::fromLatin1(request.method) + QLatin1Char(' ') + request.url.path());
    }

    QCOMPARE(order.filter(QStringLiteral("POST")),
             QStringList({QStringLiteral("POST /api/v1/albums"), QStringLiteral("POST /api/v1/media/bulk-tags")}));
    const QJsonObject album = QJsonDocument::fromJson(m_server->requestsTo("POST", albumsUrl).first().body).object();
    QCOMPARE(album.value(QStringLiteral("tag")).toString(), QStringLiteral("garden"));
    QCOMPARE(album.value(QStringLiteral("name")).toString(), QStringLiteral("Garden 2026"));
    QCOMPARE(album.value(QStringLiteral("tags")).toArray(), QJsonArray{QStringLiteral("category:comic")});
    QVERIFY(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/garden")).isEmpty());
}

// Typed in again, the tag is an album's that does not exist.
void TestTagEditor::makesNoAlbumWhoseTagWentAgain()
{
    useServerWithAlbums();
    m_editor->addNewAlbum(QStringLiteral("garden"), {}, {});
    m_editor->removeTag(QStringLiteral("album:garden"));
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("garden"));
    m_editor->addTag(albumNamespaceName, QStringLiteral("garden"));
    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));
    m_editor->setTypedName(albumNamespaceName, {});
    QSignalSpy saved(m_editor.get(), &TagEditor::saved);

    m_editor->save();

    QTRY_COMPARE(saved.count(), 1);
    QVERIFY(m_server->requestsTo("POST", albumsUrl).isEmpty());
}

void TestTagEditor::keepsTheChangesWhenTheAlbumIsRefused()
{
    useServerWithAlbums();
    m_server->answerWith("POST", albumsUrl, [](const HttpRequest&) { return fakes::problem(409, "album_exists"); });
    m_editor->addNewAlbum(QStringLiteral("garden"), {}, {});

    m_editor->save();

    QTRY_VERIFY(!m_editor->isBusy());
    QVERIFY(!m_editor->errorMessage().isEmpty());
    QVERIFY(m_editor->isEditing());
    QCOMPARE(changesShown(*m_editor).value(QStringLiteral("album:garden")), TagEditor::Change::Added);
    QVERIFY(m_server->requestsTo("POST", tagChangesUrl).isEmpty());
}

// Made, but the photo's changes were refused: saving again sends them only.
void TestTagEditor::makesANewAlbumOnlyOnce()
{
    useServerWithAlbums();
    m_server->answerWith(
        "POST", tagChangesUrl, [](const HttpRequest&) { return fakes::problem(500, "internal_error"); });
    m_editor->addNewAlbum(QStringLiteral("garden"), {}, {});
    m_editor->save();
    QTRY_VERIFY(!m_editor->errorMessage().isEmpty());
    QTRY_VERIFY(!m_editor->isBusy());
    m_server->answerWith("POST", tagChangesUrl, [](const HttpRequest&) {
        return fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray{fakes::imageJson(5)}}});
    });
    QSignalSpy saved(m_editor.get(), &TagEditor::saved);

    m_editor->save();

    QTRY_COMPARE(saved.count(), 1);
    QCOMPARE(m_server->requestsTo("POST", albumsUrl).size(), 1);
    QCOMPARE(m_server->requestsTo("POST", tagChangesUrl).size(), 2);
}

void TestTagEditor::cancelForgetsTheNewAlbum()
{
    useServerWithAlbums();
    m_editor->addNewAlbum(QStringLiteral("garden"), {}, {});
    m_editor->cancel();
    m_editor->startEditing();

    m_editor->addTag(albumNamespaceName, QStringLiteral("garden"));

    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));
}

}  // namespace photobook::tag_editor

QTEST_GUILESS_MAIN(photobook::tag_editor::TestTagEditor)

#include "TestTagEditor.moc"
