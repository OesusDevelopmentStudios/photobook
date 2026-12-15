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
const QString hiddenTag = QStringLiteral("general:e2e_misty");

std::optional<server_client::Album> albumIn(const QList<server_client::Album>& albums, const QString& tag)
{
    for (const server_client::Album& album : albums)
    {
        if (QStringLiteral("album:") + album.name == tag)
        {
            return album;
        }
    }

    return std::nullopt;
}

}  // namespace

// Three images put into an album one by one, in an order that is neither their names' nor their dates': forest,
// lake, harbour. The lake is misty, which an older app may hide. The filters belong to the user, whom the other
// end-to-end tests share, so each test leaves none behind.
class TestEndToEndAlbums : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();

    void opensAnAlbumInTheOrderItsMediaWereAdded();
    void listsTheAlbumWithItsFirstImageAsCover();
    void listsAndOpensAnAlbumAnOlderAppHides();
    void reordersTheAlbumForEveryone();
    void renamesTheAlbumForEveryone();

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
    const QList<QPair<QString, QStringList>> images{
        {QStringLiteral("a_harbour"), {QStringLiteral("e2e_album_sample")}},
        {QStringLiteral("b_forest"), {QStringLiteral("e2e_album_sample")}},
        {QStringLiteral("c_lake"), {QStringLiteral("e2e_album_sample"), QStringLiteral("e2e_misty")}},
    };
    for (const auto& [stem, generalTags] : images)
    {
        QList<AppSession::TypedTag> tags;
        for (const QString& tag : generalTags)
        {
            tags.append({QStringLiteral("general"), tag});
        }

        const auto [state, message] = session.upload(session.newSampleImage(stem), tags);
        QVERIFY2(state == FileState::Uploaded, qPrintable(message));
    }

    const QList<server_client::Media> uploaded = session.search(QStringLiteral("general:e2e_album_sample"));
    QCOMPARE(uploaded.size(), 3);
    for (const QString& fileName :
         {QStringLiteral("b_forest.png"), QStringLiteral("c_lake.png"), QStringLiteral("a_harbour.png")})
    {
        const auto image = std::ranges::find(uploaded, fileName, &server_client::Media::originalFilename);
        QVERIFY(image != uploaded.end());
        const std::optional<server_client::Media> saved = session.editTags(
            *image, [](tag_editor::TagEditor& editor) { return editor.addTag(QStringLiteral("album"), albumName); });
        QVERIFY2(saved.has_value(), qPrintable(session.tagEditorError()));
    }
}

void TestEndToEndAlbums::init()
{
    m_session = std::make_unique<AppSession>();
    QVERIFY2(m_session->logIn(*m_server, userName), qPrintable(m_session->connection().errorMessage()));
}

void TestEndToEndAlbums::cleanup()
{
    const QString error = m_session->saveHiddenFiltersAsAnOlderApp(*m_server, {});
    QVERIFY2(error.isEmpty(), qPrintable(error));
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

// The server's hidden filters belong to older apps: this one lists such an album and opens it in full.
void TestEndToEndAlbums::listsAndOpensAnAlbumAnOlderAppHides()
{
    const QString error = m_session->saveHiddenFiltersAsAnOlderApp(*m_server, {hiddenTag});
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QVERIFY(albumIn(m_session->albums(), albumTag).has_value());
    QCOMPARE(m_session->openAlbum(albumName).size(), 3);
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

}  // namespace photobook::e2e

QTEST_GUILESS_MAIN(photobook::e2e::TestEndToEndAlbums)

#include "TestEndToEndAlbums.moc"
