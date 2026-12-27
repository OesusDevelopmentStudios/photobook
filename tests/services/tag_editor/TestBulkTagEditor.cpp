/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "BulkTagEditor.hpp"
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
using fakes::namespaceJson;
using fakes::rowOf;
using server_client::HttpRequest;
using server_client::Media;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString bulkUrl = serverUrl + QStringLiteral("/api/v1/media/bulk-tags");
const QString albumsUrl = serverUrl + QStringLiteral("/api/v1/albums");
const QString albumNamespaceName = QStringLiteral("album");
const QString lastChanged = QStringLiteral("2026-11-20T18:03:11Z");

Media imageWith(int id, const QStringList& tags)
{
    Media image;
    image.id = id;
    image.originalFilename = QStringLiteral("photo_%1.jpg").arg(id);
    image.takenAt = QDateTime(QDate(2025, 7, 14), QTime(18, 3));
    image.tags = tags;
    return image;
}

// Two photos at the beach, one also tagged "photo", and an artwork
QList<Media> threeImages()
{
    return {
        imageWith(1,
                  {QStringLiteral("category:photo"), QStringLiteral("general:beach"), QStringLiteral("general:photo")}),
        imageWith(2, {QStringLiteral("category:photo"), QStringLiteral("general:beach")}),
        imageWith(3, {QStringLiteral("category:artwork"), QStringLiteral("general:summer")}),
    };
}

// What the rows show of each tag: {tag: change}
QHash<QString, TagEditor::Change> tagsShown(const BulkTagEditor& editor)
{
    QHash<QString, TagEditor::Change> shown;
    const QAbstractListModel* rows = editor.namespaceRows();
    const int tagsRole = rows->roleNames().key("tags");
    for (int row = 0; row < rows->rowCount(); ++row)
    {
        for (const QVariant& entry : rows->index(row).data(tagsRole).toList())
        {
            const QVariantMap tag = entry.toMap();
            shown.insert(tag.value(QStringLiteral("tag")).toString(),
                         static_cast<TagEditor::Change>(tag.value(QStringLiteral("change")).toInt()));
        }
    }

    return shown;
}

QJsonObject bodyOf(const HttpRequest& request)
{
    return QJsonDocument::fromJson(request.body).object();
}

}  // namespace

class TestBulkTagEditor : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void showsOnlyTheTagsAllImagesShare();
    void showsTheValueAllImagesShare();
    void restoresOnlyWhatIsToBeRemoved();
    void showsTheOwnersOfSharedTags();
    void marksATagAutomaticOnEverySelectedItem();
    void aCopyrightTagGoesWhereNoTagOfItsOwnerHoldsIt();
    void keepsAPendingRemovalInView();
    void collectsChangesUntilApplied();
    void appliesToAllImagesInOneChange();
    void setsAValueForAll();
    void removesAValueFromAll();
    void keepsAValueAsIs();
    void addsNothingEveryImageHas();
    void refusesMoreImagesThanTheServerTakes();
    void showsTheTagsOfALargeSelectionQuickly();
    void keepsTheChangesWhenTheSelectionChanges();
    void clearDropsTheChanges();
    void changesNothingWhileSending();
    void appliesTypedNamesToo();
    void keepsTheChangesWhenTheServerRefuses();

    void addsOnlyAnAlbumThatExists();
    void addsAnAlbumSomeImagesAreInWithoutAsking();
    void knowsAnAlbumOfTheSelectionBefore();
    void appliesATypedAlbumOnceItIsKnown();
    void makesANewAlbumBeforeTheChange();
    void makesNoAlbumWhoseTagWentAgain();
    void clearForgetsTheNewAlbum();

private:
    void selectImages(const QList<Media>& images);
    void useServerWithAlbums();
    void selectThreeImages();

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Namespaces> m_namespaces;
    std::unique_ptr<BulkTagEditor> m_editor;
};

void TestBulkTagEditor::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

// Logged in from the last run. A change gives every image the tag sunset.
void TestBulkTagEditor::init()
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
                                         namespaceJson(QStringLiteral("rating"),
                                                       true,
                                                       QJsonArray{QStringLiteral("public"), QStringLiteral("private")}),
                                         namespaceJson(QStringLiteral("general"), false),
                                         namespaceJson(QStringLiteral("weather"), true),
                                         namespaceJson(QStringLiteral("copyright"), false),
                                         namespaceJson(QStringLiteral("meta"), false)}}}));
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/tags"),
                     fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray()}}));
    m_server->answerWith("POST", bulkUrl, [](const HttpRequest&) {
        QJsonArray changed;
        for (const Media& image : threeImages())
        {
            QJsonObject json = fakes::imageJson(image.id);
            json[QStringLiteral("tags")] =
                QJsonArray::fromStringList(image.tags + QStringList{QStringLiteral("general:sunset")});
            changed.append(json);
        }

        return fakes::jsonResponse(200, {{QStringLiteral("items"), changed}});
    });

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_namespaces = std::make_unique<Namespaces>(m_connection.get());
    m_editor = std::make_unique<BulkTagEditor>(m_connection.get(), m_namespaces.get());
}

// A server whose namespaces are category, general, album and meta, with the albums summer_trip and garden; a new
// editor for it, with the three images selected, the first in the garden
void TestBulkTagEditor::useServerWithAlbums()
{
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/namespaces"),
                     fakes::jsonResponse(200,
                                         {{QStringLiteral("items"),
                                           QJsonArray{namespaceJson(QStringLiteral("category"), true),
                                                      namespaceJson(QStringLiteral("general"), false),
                                                      namespaceJson(albumNamespaceName, false),
                                                      namespaceJson(QStringLiteral("meta"), false)}}}));
    for (const QString& tag : {QStringLiteral("summer_trip"), QStringLiteral("garden")})
    {
        m_server->answer("GET",
                         albumsUrl + QLatin1Char('/') + tag,
                         fakes::jsonResponse(200, fakes::albumJson(tag, 1, 9, lastChanged)));
    }

    m_server->answerWith("POST", albumsUrl, [](const HttpRequest& request) {
        const QString tag = bodyOf(request).value(QStringLiteral("tag")).toString();
        return fakes::jsonResponse(201, fakes::albumJson(tag, 0, 0, lastChanged));
    });
    m_namespaces = std::make_unique<Namespaces>(m_connection.get());
    m_editor = std::make_unique<BulkTagEditor>(m_connection.get(), m_namespaces.get());
    QList<Media> images = threeImages();
    images[0].tags.append(QStringLiteral("album:garden"));
    m_editor->setMedia(images);
    QTRY_VERIFY(!rowOf(*m_editor, albumNamespaceName).isEmpty());
}

// The fake server answers at once, so the namespaces are in when this returns.
void TestBulkTagEditor::selectImages(const QList<Media>& images)
{
    m_editor->setMedia(images);
    QTRY_VERIFY(!rowOf(*m_editor, QStringLiteral("weather")).isEmpty());
    QCOMPARE(m_editor->itemCount(), images.size());
}

void TestBulkTagEditor::selectThreeImages()
{
    selectImages(threeImages());
}

// A tag of a single image would look as if all had it.
void TestBulkTagEditor::showsOnlyTheTagsAllImagesShare()
{
    selectImages(threeImages().mid(0, 2));  // both have beach; only the first has general:photo

    QCOMPARE(tagsShown(*m_editor),
             (QHash<QString, TagEditor::Change>{{QStringLiteral("general:beach"), TagEditor::Change::Kept},
                                                {QStringLiteral("category:photo"), TagEditor::Change::Kept}}));

    selectThreeImages();  // nothing shared

    QVERIFY(tagsShown(*m_editor).isEmpty());
    QVERIFY(rowOf(*m_editor, QStringLiteral("meta")).isEmpty());  // the server sets meta tags
}

// Category and rating are kept as is: the dropdown shows the value all share, or "keep as is" if they differ.
void TestBulkTagEditor::showsTheValueAllImagesShare()
{
    selectImages(threeImages().mid(0, 2));

    QVariantMap category = rowOf(*m_editor, QStringLiteral("category"));
    QVERIFY(category.value(QStringLiteral("dropdown")).toBool());
    QVERIFY(category.value(QStringLiteral("keepable")).toBool());
    QVERIFY(!category.value(QStringLiteral("changed")).toBool());
    QCOMPARE(category.value(QStringLiteral("value")).toString(), QStringLiteral("photo"));

    selectThreeImages();

    category = rowOf(*m_editor, QStringLiteral("category"));
    QVERIFY(!category.value(QStringLiteral("changed")).toBool());
    QCOMPARE(category.value(QStringLiteral("value")).toString(), QString());
    QCOMPARE(category.value(QStringLiteral("options")).toStringList(),
             QStringList({QStringLiteral("artwork"), QStringLiteral("photo")}));  // of any image
}

void TestBulkTagEditor::marksATagAutomaticOnEverySelectedItem()
{
    const QStringList tags{QStringLiteral("general:beach"), QStringLiteral("general:summer")};
    Media first = imageWith(1, tags);
    Media second = imageWith(2, tags);
    first.autoTags = {QStringLiteral("general:beach"), QStringLiteral("general:summer")};
    second.autoTags = {QStringLiteral("general:beach")};

    selectImages({first, second});

    QVERIFY(fakes::isMarked(*m_editor, QStringLiteral("general:beach")));
    QVERIFY(!fakes::isMarked(*m_editor, QStringLiteral("general:summer")));  // a human's on one of them
    QVERIFY(m_editor->removeTag(QStringLiteral("general:beach")));
    QVERIFY(fakes::isMarked(*m_editor, QStringLiteral("general:beach")));
    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("boat")));
    QVERIFY(!fakes::isMarked(*m_editor, QStringLiteral("general:boat")));
}

// Held on every item, it cannot go; on one of them only, it goes from the other.
void TestBulkTagEditor::aCopyrightTagGoesWhereNoTagOfItsOwnerHoldsIt()
{
    const QString hero = QStringLiteral("general:hero@sample_studio");
    const QString copyright = QStringLiteral("copyright:sample_studio");
    const auto isRemovable = [this, copyright]() {
        return entryOf(*m_editor, copyright).value(QStringLiteral("removable")).toBool();
    };
    selectImages({imageWith(1, {hero, copyright}), imageWith(2, {hero, copyright})});
    QVERIFY(!isRemovable());
    QVERIFY(!m_editor->removeTag(copyright));
    QVERIFY(!m_editor->hasChanges());

    QVERIFY(m_editor->removeTag(hero));
    QVERIFY(isRemovable());
    m_editor->clear();

    m_editor->setMedia({imageWith(1, {hero, copyright}), imageWith(2, {copyright})});
    QVERIFY(isRemovable());
    QVERIFY(m_editor->removeTag(copyright));
    QCOMPARE(tagsShown(*m_editor).value(copyright), TagEditor::Change::Removed);

    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("villain@sample_studio")));  // on both
    QCOMPARE(tagsShown(*m_editor).value(copyright), TagEditor::Change::Kept);
    QVERIFY(!isRemovable());

    // Still pending for a selection where not every item has it
    m_editor->clear();
    QVERIFY(m_editor->removeTag(copyright));
    m_editor->setMedia({imageWith(1, {hero, copyright}), imageWith(3, {})});
    QCOMPARE(tagsShown(*m_editor).value(copyright), TagEditor::Change::Removed);
}

void TestBulkTagEditor::restoresOnlyWhatIsToBeRemoved()
{
    selectImages(threeImages().mid(0, 2));
    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("scan")));

    QVERIFY(!m_editor->restoreTag(QStringLiteral("category:scan")));  // an added one, which no image has

    QCOMPARE(tagsShown(*m_editor).value(QStringLiteral("category:scan")), TagEditor::Change::Added);

    QVERIFY(m_editor->removeTag(QStringLiteral("general:beach")));
    m_editor->setMedia({});
    QVERIFY(!m_editor->restoreTag(QStringLiteral("general:beach")));  // nothing is selected
    selectImages({threeImages().at(2)});                              // without beach, whose removal stays

    QVERIFY(m_editor->restoreTag(QStringLiteral("general:beach")));

    QVERIFY(m_editor->restoreTag(QStringLiteral("category:artwork")));  // the image's own, replaced by scan
    QVERIFY(!m_editor->hasChanges());
}

void TestBulkTagEditor::showsTheOwnersOfSharedTags()
{
    const QStringList tags{QStringLiteral("category:screenshot@sample_studio"),
                           QStringLiteral("general:hero@sample_studio")};
    selectImages({imageWith(1, tags), imageWith(2, tags)});

    const QVariantMap hero = entryOf(*m_editor, QStringLiteral("general:hero@sample_studio"));
    QCOMPARE(hero.value(QStringLiteral("name")).toString(), QStringLiteral("hero"));
    QCOMPARE(hero.value(QStringLiteral("owner")).toString(), QStringLiteral("sample_studio"));
    const QVariantMap category = rowOf(*m_editor, QStringLiteral("category"));
    QCOMPARE(category.value(QStringLiteral("value")).toString(), QStringLiteral("screenshot@sample_studio"));
    QVERIFY(
        category.value(QStringLiteral("options")).toStringList().contains(QStringLiteral("screenshot@sample_studio")));
}

// Changes stay when the selection changes: a removal stays in view, to be undone, also once not all share the tag.
void TestBulkTagEditor::keepsAPendingRemovalInView()
{
    selectImages(threeImages().mid(0, 2));
    QVERIFY(m_editor->removeTag(QStringLiteral("general:beach")));

    selectThreeImages();

    QCOMPARE(tagsShown(*m_editor).value(QStringLiteral("general:beach")), TagEditor::Change::Removed);
    QVERIFY(m_editor->restoreTag(QStringLiteral("general:beach")));
    QVERIFY(!tagsShown(*m_editor).contains(QStringLiteral("general:beach")));
}

void TestBulkTagEditor::collectsChangesUntilApplied()
{
    selectThreeImages();

    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("Sunset")));
    QVERIFY(m_editor->removeTag(QStringLiteral("general:beach")));

    QVERIFY(m_editor->hasChanges());
    QVERIFY(m_server->requestsTo("POST", bulkUrl).isEmpty());
    const QHash<QString, TagEditor::Change> shown = tagsShown(*m_editor);
    QCOMPARE(shown.value(QStringLiteral("general:sunset")), TagEditor::Change::Added);
    QCOMPARE(shown.value(QStringLiteral("general:beach")), TagEditor::Change::Removed);
}

// One request for all; the server answers with the images as they are then
void TestBulkTagEditor::appliesToAllImagesInOneChange()
{
    selectThreeImages();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));
    m_editor->removeTag(QStringLiteral("general:beach"));
    QSignalSpy applied(m_editor.get(), &BulkTagEditor::applied);
    QSignalSpy mediaUpdated(m_editor.get(), &BulkTagEditor::mediaUpdated);

    m_editor->apply();

    QTRY_COMPARE(mediaUpdated.count(), 3);
    QCOMPARE(applied.count(), 1);
    const QList<HttpRequest> changes = m_server->requestsTo("POST", bulkUrl);
    QCOMPARE(changes.size(), 1);
    QVERIFY(m_server->requestsTo("GET", serverUrl + QStringLiteral("/api/v1/media/1")).isEmpty());
    QCOMPARE(bodyOf(changes.first()).value(QStringLiteral("media_ids")).toArray(), QJsonArray({1, 2, 3}));
    QCOMPARE(bodyOf(changes.first()).value(QStringLiteral("add_tags")).toArray(),
             QJsonArray{QStringLiteral("general:sunset")});
    QCOMPARE(bodyOf(changes.first()).value(QStringLiteral("remove_tags")).toArray(),
             QJsonArray{QStringLiteral("general:beach")});
    QVERIFY(mediaUpdated.first().first().value<Media>().tags.contains(QStringLiteral("general:sunset")));
    QVERIFY(!m_editor->hasChanges());
    // The images as they are now: all have it
    QCOMPARE(tagsShown(*m_editor).value(QStringLiteral("general:sunset")), TagEditor::Change::Kept);
}

void TestBulkTagEditor::setsAValueForAll()
{
    selectImages(threeImages().mid(0, 2));  // both photos

    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("artwork")));

    const QVariantMap category = rowOf(*m_editor, QStringLiteral("category"));
    QCOMPARE(category.value(QStringLiteral("value")).toString(), QStringLiteral("artwork"));
    QVERIFY(category.value(QStringLiteral("changed")).toBool());
    QCOMPARE(tagsShown(*m_editor).value(QStringLiteral("category:photo")), TagEditor::Change::Removed);
}

void TestBulkTagEditor::removesAValueFromAll()
{
    selectThreeImages();

    QVERIFY(m_editor->setSingleValue(QStringLiteral("category"), QString()));
    m_editor->apply();

    QTRY_COMPARE(m_server->requestsTo("POST", bulkUrl).size(), 1);
    const QJsonArray removed =
        bodyOf(m_server->requestsTo("POST", bulkUrl).first()).value(QStringLiteral("remove_tags")).toArray();
    QCOMPARE(removed, QJsonArray({QStringLiteral("category:photo"), QStringLiteral("category:artwork")}));
}

void TestBulkTagEditor::keepsAValueAsIs()
{
    selectThreeImages();
    m_editor->setSingleValue(QStringLiteral("category"), QStringLiteral("artwork"));

    m_editor->keepValue(QStringLiteral("category"));

    QVERIFY(!m_editor->hasChanges());
    QVERIFY(!rowOf(*m_editor, QStringLiteral("category")).value(QStringLiteral("changed")).toBool());
}

void TestBulkTagEditor::addsNothingEveryImageHas()
{
    m_editor->setMedia(threeImages().mid(0, 2));  // both have beach

    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("beach")));

    QVERIFY(!m_editor->hasChanges());
}

void TestBulkTagEditor::refusesMoreImagesThanTheServerTakes()
{
    QList<Media> tooMany;
    for (int id = 1; id <= BulkTagEditor::maximumItemCount + 1; ++id)
    {
        tooMany.append(imageWith(id, {QStringLiteral("general:beach")}));
    }

    m_editor->setMedia(tooMany);
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));
    m_editor->apply();

    QVERIFY(!m_editor->errorMessage().isEmpty());  // the numbers are written as the user's language does
    QVERIFY(m_server->requestsTo("POST", bulkUrl).isEmpty());
    QVERIFY(m_editor->hasChanges());
}

// The rows are laid out again on every change of the selection: with as many items as can be changed at once,
// it takes milliseconds, not seconds.
void TestBulkTagEditor::showsTheTagsOfALargeSelectionQuickly()
{
    QList<Media> images;
    for (int id = 1; id <= BulkTagEditor::maximumItemCount; ++id)
    {
        QStringList tags{QStringLiteral("category:photo"), QStringLiteral("general:beach")};
        for (int tag = 0; tag < 18; ++tag)
        {
            tags.append(QStringLiteral("general:place_%1").arg((id + tag) % 300));
        }

        images.append(imageWith(id, tags));
    }

    selectImages(images.mid(0, 1));  // the namespaces are in
    QElapsedTimer timer;
    timer.start();

    m_editor->setMedia(images);

    QCOMPARE_LT(timer.elapsed(), 300);  // 1.7 s when each tag was counted for every item that has it
    QCOMPARE(tagsShown(*m_editor),
             (QHash<QString, TagEditor::Change>{{QStringLiteral("general:beach"), TagEditor::Change::Kept},
                                                {QStringLiteral("category:photo"), TagEditor::Change::Kept}}));
}

// The changes apply to whatever is selected on Apply.
void TestBulkTagEditor::keepsTheChangesWhenTheSelectionChanges()
{
    selectThreeImages();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));

    m_editor->setMedia(threeImages().mid(2));
    m_editor->apply();

    QTRY_COMPARE(m_server->requestsTo("POST", bulkUrl).size(), 1);
    QCOMPARE(bodyOf(m_server->requestsTo("POST", bulkUrl).first()).value(QStringLiteral("media_ids")).toArray(),
             QJsonArray{3});
}

void TestBulkTagEditor::clearDropsTheChanges()
{
    selectThreeImages();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));
    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("sea"));

    m_editor->clear();

    QVERIFY(!m_editor->hasChanges());
    QVERIFY(m_editor->typedName(QStringLiteral("general")).isEmpty());
}

void TestBulkTagEditor::changesNothingWhileSending()
{
    selectImages(threeImages().mid(0, 2));
    QVERIFY(m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset")));
    m_server->holdAnswers = true;
    m_editor->apply();
    QVERIFY(m_editor->isBusy());

    QVERIFY(!m_editor->addTag(QStringLiteral("general"), QStringLiteral("rain")));
    QVERIFY(!m_editor->removeTag(QStringLiteral("general:beach")));
    QVERIFY(!m_editor->setSingleValue(QStringLiteral("category"), {}));

    QCOMPARE(tagsShown(*m_editor),
             (QHash<QString, TagEditor::Change>{{QStringLiteral("general:beach"), TagEditor::Change::Kept},
                                                {QStringLiteral("general:sunset"), TagEditor::Change::Added},
                                                {QStringLiteral("category:photo"), TagEditor::Change::Kept}}));
    m_server->releaseAnswers();
}

void TestBulkTagEditor::appliesTypedNamesToo()
{
    selectThreeImages();
    m_editor->setTypedName(QStringLiteral("general"), QStringLiteral("Sea"));
    QVERIFY(m_editor->hasChanges());

    m_editor->apply();

    QTRY_COMPARE(m_server->requestsTo("POST", bulkUrl).size(), 1);
    QCOMPARE(bodyOf(m_server->requestsTo("POST", bulkUrl).first()).value(QStringLiteral("add_tags")).toArray(),
             QJsonArray{QStringLiteral("general:sea")});
}

void TestBulkTagEditor::keepsTheChangesWhenTheServerRefuses()
{
    m_server->answerWith("POST", bulkUrl, [](const HttpRequest&) { return fakes::problem(404, "not_found"); });
    selectThreeImages();
    m_editor->addTag(QStringLiteral("general"), QStringLiteral("sunset"));

    m_editor->apply();

    QTRY_VERIFY(!m_editor->errorMessage().isEmpty());
    QVERIFY(!m_editor->isBusy());
    QVERIFY(m_editor->hasChanges());
}

void TestBulkTagEditor::addsOnlyAnAlbumThatExists()
{
    useServerWithAlbums();

    m_editor->setTypedName(albumNamespaceName, QStringLiteral("nowhere"));
    m_editor->addTag(albumNamespaceName, QStringLiteral("nowhere"));
    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("Summer Trip"));
    m_editor->addTag(albumNamespaceName, QStringLiteral("Summer Trip"));

    QTRY_COMPARE(tagsShown(*m_editor).value(QStringLiteral("album:summer_trip")), TagEditor::Change::Added);
    QVERIFY(!tagsShown(*m_editor).contains(QStringLiteral("album:nowhere")));
}

void TestBulkTagEditor::addsAnAlbumSomeImagesAreInWithoutAsking()
{
    useServerWithAlbums();

    QVERIFY(m_editor->addTag(albumNamespaceName, QStringLiteral("garden")));

    QCOMPARE(tagsShown(*m_editor).value(QStringLiteral("album:garden")), TagEditor::Change::Added);
    QVERIFY(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/garden")).isEmpty());
}

void TestBulkTagEditor::knowsAnAlbumOfTheSelectionBefore()
{
    useServerWithAlbums();
    const QList<Media> without = threeImages();
    QList<Media> images = without;
    images[0].tags.append(QStringLiteral("album:garden"));

    QVERIFY(m_editor->addTag(albumNamespaceName, QStringLiteral("garden")));  // to the other two
    m_editor->setMedia(without);
    QVERIFY(m_editor->addTag(albumNamespaceName, QStringLiteral("garden")));  // added already

    m_editor->clear();
    m_editor->setMedia(images);
    QVERIFY(m_editor->removeTag(QStringLiteral("album:garden")));
    m_editor->setMedia(without);
    QVERIFY(m_editor->addTag(albumNamespaceName, QStringLiteral("garden")));  // not removed after all

    QVERIFY(!m_editor->hasChanges());
    QVERIFY(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/garden")).isEmpty());
}

void TestBulkTagEditor::appliesATypedAlbumOnceItIsKnown()
{
    useServerWithAlbums();
    m_editor->setTypedName(albumNamespaceName, QStringLiteral("summer trip"));
    QSignalSpy applied(m_editor.get(), &BulkTagEditor::applied);
    m_server->holdAnswers = true;

    m_editor->apply();

    QTRY_COMPARE(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/summer_trip")).size(), 1);
    QVERIFY(m_editor->isBusy());
    m_server->holdAnswers = false;
    m_server->releaseAnswers();
    QTRY_COMPARE(applied.count(), 1);
    QCOMPARE(bodyOf(m_server->requestsTo("POST", bulkUrl).first()).value(QStringLiteral("add_tags")).toArray(),
             QJsonArray{QStringLiteral("album:summer_trip")});
}

// The server would make an album for the new tag by itself, without the name and category.
void TestBulkTagEditor::makesANewAlbumBeforeTheChange()
{
    useServerWithAlbums();
    QVERIFY(m_editor->addNewAlbum(QStringLiteral("party"), QStringLiteral("Party"), QStringLiteral("comic")));
    QCOMPARE(tagsShown(*m_editor).value(QStringLiteral("album:party")), TagEditor::Change::Added);
    QSignalSpy applied(m_editor.get(), &BulkTagEditor::applied);

    m_editor->apply();

    QTRY_COMPARE(applied.count(), 1);
    QStringList posts;
    for (const HttpRequest& request : m_server->requests)
    {
        if (request.method == "POST")
        {
            posts.append(request.url.path());
        }
    }

    QCOMPARE(posts, QStringList({QStringLiteral("/api/v1/albums"), QStringLiteral("/api/v1/media/bulk-tags")}));
    const QJsonObject album = bodyOf(m_server->requestsTo("POST", albumsUrl).first());
    QCOMPARE(album.value(QStringLiteral("name")).toString(), QStringLiteral("Party"));
    QCOMPARE(album.value(QStringLiteral("tags")).toArray(), QJsonArray{QStringLiteral("category:comic")});
}

// Typed in again, the tag is an album's that does not exist.
void TestBulkTagEditor::makesNoAlbumWhoseTagWentAgain()
{
    useServerWithAlbums();
    m_editor->addNewAlbum(QStringLiteral("party"), {}, {});
    m_editor->removeTag(QStringLiteral("album:party"));

    m_editor->setTypedName(albumNamespaceName, QStringLiteral("party"));
    m_editor->addTag(albumNamespaceName, QStringLiteral("party"));

    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));
}

void TestBulkTagEditor::clearForgetsTheNewAlbum()
{
    useServerWithAlbums();
    m_editor->addNewAlbum(QStringLiteral("party"), {}, {});
    m_editor->clear();

    m_editor->addTag(albumNamespaceName, QStringLiteral("party"));

    QTRY_COMPARE(m_editor->errorMessage(), i18nc("@info", "There is no such album."));
}

}  // namespace photobook::tag_editor

QTEST_GUILESS_MAIN(photobook::tag_editor::TestBulkTagEditor)

#include "TestBulkTagEditor.moc"
