/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <optional>

#include <KLocalizedString>
#include <QTest>

#include "e2e/AppSession.hpp"
#include "e2e/EndToEndServer.hpp"

namespace photobook::e2e
{

namespace
{

using FileState = uploader::Uploader::FileState;

const QString albumName = QStringLiteral("e2e_trip");
const QString albumTag = QStringLiteral("album:") + albumName;

std::optional<server_client::Album> albumIn(const QList<server_client::Album>& albums, const QString& tag)
{
    for (const server_client::Album& album : albums)
    {
        if (QStringLiteral("album:") + album.tag == tag)
        {
            return album;
        }
    }

    return std::nullopt;
}

}  // namespace

// Three images put into an album one by one, in an order that is neither their names' nor their dates': forest,
// lake, harbour. The album is made with the first, as New Album makes it; the others get its tag typed in.
class TestEndToEndAlbums : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void madeTheAlbumWithItsNameAndCategory();
    void findsAnAlbumByItsTagsOrName();
    void opensAnAlbumInTheOrderItsMediaWereAdded();
    void listsTheAlbumWithItsFirstImageAsCover();
    void reordersTheAlbumForEveryone();
    void renamesTheAlbumForEveryone();
    void editsTheAlbumForEveryone();
    void uploadsIntoANewAlbum();
    void changesManyAlbumsAtOnce();

private:
    std::optional<EndToEndServer> m_server;
    std::unique_ptr<AppSession> m_session;
};

void TestEndToEndAlbums::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
    m_server = EndToEndServer::fromEnvironment();
    if (!m_server.has_value())
    {
        QSKIP("No server: run tests/e2e/run_end_to_end_tests.py");
    }

    AppSession session;
    QVERIFY(session.logIn(*m_server, userName));
    for (const QString& stem : {QStringLiteral("a_harbour"), QStringLiteral("b_forest"), QStringLiteral("c_lake")})
    {
        const auto [state, message] = session.upload(session.newSampleImage(stem),
                                                     {{QStringLiteral("general"), QStringLiteral("e2e_album_sample")}});
        QVERIFY2(state == FileState::Uploaded, qPrintable(message));
    }

    const QList<server_client::Media> uploaded = session.search(QStringLiteral("general:e2e_album_sample"));
    QCOMPARE(uploaded.size(), 3);
    for (const QString& fileName :
         {QStringLiteral("b_forest.png"), QStringLiteral("c_lake.png"), QStringLiteral("a_harbour.png")})
    {
        const auto image = std::ranges::find(uploaded, fileName, &server_client::Media::originalFilename);
        QVERIFY(image != uploaded.end());
        const bool first = fileName == QLatin1String("b_forest.png");
        const std::optional<server_client::Media> saved =
            session.editTags(*image, [first](tag_editor::TagEditor& editor) {
                if (first)
                {
                    return editor.addNewAlbum(albumName, QStringLiteral("E2E Trip"), QStringLiteral("comic"));
                }

                editor.setTypedName(QStringLiteral("album"), albumName);  // saved once the server knows the album
                return true;
            });
        QVERIFY2(saved.has_value(), qPrintable(session.tagEditorError()));
        QVERIFY(saved->tags.contains(albumTag));
    }
}

void TestEndToEndAlbums::init()
{
    m_session = std::make_unique<AppSession>();
    QVERIFY2(m_session->logIn(*m_server, userName), qPrintable(m_session->connection().errorMessage()));
}

void TestEndToEndAlbums::madeTheAlbumWithItsNameAndCategory()
{
    const std::optional<server_client::Album> album = albumIn(m_session->albums(), albumTag);

    QVERIFY(album.has_value());
    QCOMPARE(album->name, QStringLiteral("E2E Trip"));
    QVERIFY(album->tags.contains(QStringLiteral("category:comic")));
}

// The server searches: by its category, by part of its name, by its rating, inside an album tab; sorting:
// uploadsIntoANewAlbum
void TestEndToEndAlbums::findsAnAlbumByItsTagsOrName()
{
    QVERIFY(albumIn(m_session->albums(QStringLiteral("category:comic")), albumTag).has_value());
    QVERIFY(albumIn(m_session->albums(QStringLiteral("trip")), albumTag).has_value());
    QVERIFY(!albumIn(m_session->albums(QStringLiteral("-category:comic")), albumTag).has_value());
    QVERIFY(m_session->albums(QStringLiteral("nothing_like_it")).isEmpty());
    QVERIFY(albumIn(m_session->albums(QStringLiteral("rating:public")), albumTag).has_value());  // that of its photos
    QVERIFY(!albumIn(m_session->albums(QStringLiteral("-rating:public")), albumTag).has_value());

    m_session->setAlbumTabQuery(QStringLiteral("-category:comic"));
    QVERIFY(!albumIn(m_session->albums(QStringLiteral("trip")), albumTag).has_value());
    m_session->setAlbumTabQuery(QStringLiteral("category:comic"));
    QVERIFY(albumIn(m_session->albums(QStringLiteral("trip")), albumTag).has_value());
}

void TestEndToEndAlbums::opensAnAlbumInTheOrderItsMediaWereAdded()
{
    QCOMPARE(
        fileNamesOf(m_session->openAlbum(albumName)),
        QStringList({QStringLiteral("b_forest.png"), QStringLiteral("c_lake.png"), QStringLiteral("a_harbour.png")}));
    QVERIFY(m_session->albumError().isEmpty());
}

void TestEndToEndAlbums::listsTheAlbumWithItsFirstImageAsCover()
{
    const std::optional<server_client::Album> album = albumIn(m_session->albums(), albumTag);

    QVERIFY(album.has_value());
    QCOMPARE(album->mediaCount, 3);
    const QList<server_client::Media> images = m_session->openAlbum(albumName);
    QVERIFY(!images.isEmpty());
    QCOMPARE(album->coverThumbnailLink.path(), images.first().thumbnailLink.path());  // the forest, added first
}

// Moved, read back by another session, and moved back for the other tests
void TestEndToEndAlbums::reordersTheAlbumForEveryone()
{
    const QList<server_client::Media> images = m_session->openAlbum(albumName);
    QCOMPARE(images.size(), 3);  // b_forest, c_lake, a_harbour
    const auto move = [this](const QList<int>& mediaIds, std::optional<int> beforeMediaId) {
        QFuture<server_client::Result<void>> moved =
            m_session->connection().loggedInClient()->moveInAlbum(albumName, mediaIds, beforeMediaId);
        return QTest::qWaitFor([&moved]() { return moved.isFinished(); }, answerTimeout) && moved.result().has_value();
    };

    QVERIFY(move({images.at(2).id}, images.at(0).id));  // a_harbour first

    AppSession other;
    QVERIFY(other.logIn(*m_server, restrictedUserName));
    QCOMPARE(
        fileNamesOf(other.openAlbum(albumName)),
        QStringList({QStringLiteral("a_harbour.png"), QStringLiteral("b_forest.png"), QStringLiteral("c_lake.png")}));
    QVERIFY(move({images.at(2).id}, std::nullopt));
    QCOMPARE(fileNamesOf(m_session->openAlbum(albumName)).last(), QStringLiteral("a_harbour.png"));
}

// The server writes the name its way; the album keeps its order. Renamed back for the other tests.
void TestEndToEndAlbums::renamesTheAlbumForEveryone()
{
    const QStringList order = fileNamesOf(m_session->openAlbum(albumName));

    const std::expected<QString, QString> renamed = m_session->renameAlbum(albumName, QStringLiteral("E2E Holiday"));

    QVERIFY2(renamed.has_value(), qPrintable(renamed.error_or({})));
    QCOMPARE(*renamed, QStringLiteral("e2e_holiday"));
    AppSession other;
    QVERIFY(other.logIn(*m_server, restrictedUserName));
    QCOMPARE(fileNamesOf(other.openAlbum(*renamed)), order);
    QVERIFY(other.openAlbum(albumName).isEmpty());
    QVERIFY(albumIn(other.albums(), QStringLiteral("album:e2e_holiday")).has_value());
    QCOMPARE(m_session->renameAlbum(*renamed, albumName).value_or({}), albumName);
}

// Its name, rating and tags; put back for the other tests. The album's photos keep theirs.
void TestEndToEndAlbums::editsTheAlbumForEveryone()
{
    tag_editor::AlbumEditor& editor = m_session->albumEditor(albumName);
    QVERIFY2(editor.canEdit(), qPrintable(editor.errorMessage()));
    QCOMPARE(editor.rating(), QStringLiteral("public"));
    const auto saved = [&editor]() {
        editor.save();
        return QTest::qWaitFor([&editor]() { return !editor.isBusy(); }, answerTimeout) && !editor.isEditing();
    };

    editor.startEditing();
    editor.setNewName(QStringLiteral("Our Trip!"));
    QVERIFY(QTest::qWaitFor(
        [&editor]() { return editor.setSingleValue(QStringLiteral("rating"), QStringLiteral("private")); },
        answerTimeout));  // once the ratings are in
    QVERIFY(editor.setSingleValue(QStringLiteral("category"), QStringLiteral("portfolio")));
    QVERIFY(editor.addTag(QStringLiteral("general"), QStringLiteral("Sunny Days")));
    QVERIFY2(saved(), qPrintable(editor.errorMessage()));

    AppSession other;
    QVERIFY(other.logIn(*m_server, userName));
    const std::optional<server_client::Album> album = albumIn(other.albums(), albumTag);
    QVERIFY(album.has_value());
    QCOMPARE(album->name, QStringLiteral("Our Trip!"));
    QCOMPARE(album->rating, QStringLiteral("private"));
    QVERIFY(album->ratingIsChosen);
    QVERIFY(album->tags.contains(QStringLiteral("category:portfolio")));
    QVERIFY(album->tags.contains(QStringLiteral("general:sunny_days")));

    editor.startEditing();
    QVERIFY(editor.setSingleValue(QStringLiteral("rating"), {}));
    editor.setNewTag(QStringLiteral("a/b"));
    QVERIFY(!saved());
    QVERIFY(!editor.errorMessage().isEmpty());
    editor.setNewTag(albumName);
    editor.setNewName(QStringLiteral("e2e trip"));
    QVERIFY2(saved(), qPrintable(editor.errorMessage()));
    QVERIFY(!editor.ratingIsChosen());
}

// Made before the file is sent, with its name and category. With one item, it comes before the trip's three when the
// smallest come first.
void TestEndToEndAlbums::uploadsIntoANewAlbum()
{
    const auto [state, message] = m_session->upload(
        m_session->newSampleImage(QStringLiteral("d_meadow")),
        {},
        AppSession::NewAlbum{QStringLiteral("e2e_meadow"), QStringLiteral("E2E Meadow"), QStringLiteral("portfolio")});

    QVERIFY2(state == FileState::Uploaded, qPrintable(message));
    const std::optional<server_client::Album> album = albumIn(m_session->albums(), QStringLiteral("album:e2e_meadow"));
    QVERIFY(album.has_value());
    QCOMPARE(album->name, QStringLiteral("E2E Meadow"));
    QCOMPARE(album->mediaCount, 1);
    QVERIFY(album->tags.contains(QStringLiteral("category:portfolio")));
    const QList<server_client::Album> smallestFirst = m_session->albums({}, library::Albums::Sort::SmallestFirst);
    QVERIFY(std::ranges::is_sorted(smallestFirst, {}, &server_client::Album::mediaCount));
    const QList<server_client::Album> largestFirst = m_session->albums({}, library::Albums::Sort::LargestFirst);
    QVERIFY(std::ranges::is_sorted(largestFirst, std::ranges::greater{}, &server_client::Album::mediaCount));
    QVERIFY(largestFirst.size() > 1 && largestFirst.first().mediaCount > largestFirst.last().mediaCount);
}

// The trip and the meadow: a rating, a category and a tag for both, then the automatic rating again
void TestEndToEndAlbums::changesManyAlbumsAtOnce()
{
    const auto bothAlbums = [this]() {
        const QList<server_client::Album> all = m_session->albums();
        return QList{albumIn(all, albumTag).value_or(server_client::Album{}),
                     albumIn(all, QStringLiteral("album:e2e_meadow")).value_or(server_client::Album{})};
    };
    tag_editor::BulkAlbumEditor& editor = m_session->bulkAlbumEditor();
    const auto applied = [&editor]() {
        editor.apply();
        return QTest::qWaitFor([&editor]() { return !editor.isBusy(); }, answerTimeout) && !editor.hasChanges();
    };
    const QString rating = QStringLiteral("rating");
    editor.setAlbums(bothAlbums());

    QVERIFY(QTest::qWaitFor([&]() { return editor.setSingleValue(rating, QStringLiteral("private")); },
                            answerTimeout));  // once the ratings are in
    QVERIFY(editor.setSingleValue(QStringLiteral("category"), QStringLiteral("comic")));
    QVERIFY(editor.addTag(QStringLiteral("general"), QStringLiteral("E2E Both")));
    QVERIFY2(applied(), qPrintable(editor.errorMessage()));

    for (const server_client::Album& album : bothAlbums())
    {
        QCOMPARE(album.rating, QStringLiteral("private"));
        QVERIFY(album.ratingIsChosen);
        QVERIFY(album.tags.contains(QStringLiteral("category:comic")));
        QVERIFY(!album.tags.contains(QStringLiteral("category:portfolio")));
        QVERIFY(album.tags.contains(QStringLiteral("general:e2e_both")));
    }

    QVERIFY(editor.setSingleValue(rating, {}));
    QVERIFY(editor.removeTag(QStringLiteral("general:e2e_both")));
    QVERIFY2(applied(), qPrintable(editor.errorMessage()));

    for (const server_client::Album& album : bothAlbums())
    {
        QCOMPARE(album.rating, QStringLiteral("public"));
        QVERIFY(!album.ratingIsChosen);
        QVERIFY(!album.tags.contains(QStringLiteral("general:e2e_both")));
    }
}

}  // namespace photobook::e2e

QTEST_GUILESS_MAIN(photobook::e2e::TestEndToEndAlbums)

#include "TestEndToEndAlbums.moc"
