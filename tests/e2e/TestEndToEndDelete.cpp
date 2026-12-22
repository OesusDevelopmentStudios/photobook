/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <algorithm>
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

const QString albumName = QStringLiteral("e2e_gone");

template <typename T> std::optional<T> answerOf(QFuture<T> future)
{
    if (!QTest::qWaitFor([&future]() { return future.isFinished(); }, answerTimeout))
    {
        return std::nullopt;
    }

    return future.result();
}

bool hasAlbum(const QList<server_client::Album>& albums, const QString& tag)
{
    return std::ranges::any_of(albums, [&tag](const server_client::Album& album) { return album.tag == tag; });
}

}  // namespace

// sample_user may delete; restrictedUser may not.
class TestEndToEndDelete : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();

    void deletesAnItemFromSearchAndAlbum();
    void deletesManyAtOnce();
    void refusesAUserWithoutThePermission();

private:
    // Uploaded with a tag of its own, general:<tag>, and into the album; the item as the server has it then
    std::optional<server_client::Media> upload(AppSession& session, const QString& stem, const QString& tag);

    std::optional<EndToEndServer> m_server;
};

void TestEndToEndDelete::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
    m_server = EndToEndServer::fromEnvironment();
    if (!m_server.has_value())
    {
        QSKIP("No server: run tests/e2e/run_end_to_end_tests.py");
    }

    // The uploads go into it: only an album that exists can be typed in.
    AppSession session;
    QVERIFY(session.logIn(*m_server, userName));
    const std::optional<server_client::Result<server_client::Album>> made =
        answerOf(session.connection().loggedInClient()->createAlbum({.tag = albumName}));
    QVERIFY(made.has_value() && made->has_value());
}

std::optional<server_client::Media>
TestEndToEndDelete::upload(AppSession& session, const QString& stem, const QString& tag)
{
    const auto [state, message] = session.upload(
        session.newSampleImage(stem), {{QStringLiteral("general"), tag}, {QStringLiteral("album"), albumName}});
    if (state != FileState::Uploaded)
    {
        qWarning("Upload: %s", qPrintable(message));
        return std::nullopt;
    }

    const QList<server_client::Media> found = session.search(QStringLiteral("general:") + tag);
    return found.size() == 1 ? std::optional(found.first()) : std::nullopt;
}

void TestEndToEndDelete::deletesAnItemFromSearchAndAlbum()
{
    AppSession session;
    QVERIFY(session.logIn(*m_server, userName));
    QVERIFY(session.connection().mayDeleteMedia());
    const std::optional<server_client::Media> item =
        upload(session, QStringLiteral("e2e_doomed"), QStringLiteral("e2e_doomed"));
    QVERIFY(item.has_value());
    QVERIFY(hasAlbum(session.albums(), albumName));

    const std::optional<server_client::Result<int>> deleted =
        answerOf(session.connection().loggedInClient()->deleteMedia({item->id}));

    QVERIFY(deleted.has_value() && deleted->has_value());
    QVERIFY(session.search(QStringLiteral("general:e2e_doomed")).isEmpty());
    QVERIFY(!hasAlbum(session.albums(), albumName));  // its only item is gone
}

void TestEndToEndDelete::deletesManyAtOnce()
{
    AppSession session;
    QVERIFY(session.logIn(*m_server, userName));
    const std::optional<server_client::Media> first =
        upload(session, QStringLiteral("e2e_pair_1"), QStringLiteral("e2e_pair"));
    QVERIFY(first.has_value());
    const auto [state, message] = session.upload(session.newSampleImage(QStringLiteral("e2e_pair_2")),
                                                 {{QStringLiteral("general"), QStringLiteral("e2e_pair")}});
    QCOMPARE(state, FileState::Uploaded);
    const QList<server_client::Media> pair = session.search(QStringLiteral("general:e2e_pair"));
    QCOMPARE(pair.size(), 2);

    const std::optional<server_client::Result<int>> deleted =
        answerOf(session.connection().loggedInClient()->deleteMedia({pair.first().id, pair.last().id}));

    QVERIFY(deleted.has_value());
    QCOMPARE(deleted->value(), 2);
    QVERIFY(session.search(QStringLiteral("general:e2e_pair")).isEmpty());
}

void TestEndToEndDelete::refusesAUserWithoutThePermission()
{
    AppSession session;
    QVERIFY(session.logIn(*m_server, restrictedUserName));
    QVERIFY(!session.connection().mayDeleteMedia());
    const std::optional<server_client::Media> item =
        upload(session, QStringLiteral("e2e_kept"), QStringLiteral("e2e_kept"));
    QVERIFY(item.has_value());

    const std::optional<server_client::Result<int>> deleted =
        answerOf(session.connection().loggedInClient()->deleteMedia({item->id}));

    QVERIFY(deleted.has_value() && !deleted->has_value());
    QCOMPARE(deleted->error().code, QStringLiteral("delete_not_allowed"));
    QCOMPARE(session.search(QStringLiteral("general:e2e_kept")).size(), 1);
}

}  // namespace photobook::e2e

QTEST_GUILESS_MAIN(photobook::e2e::TestEndToEndDelete)

#include "TestEndToEndDelete.moc"
