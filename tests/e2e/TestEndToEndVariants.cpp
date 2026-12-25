/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <optional>

#include <KLocalizedString>
#include <QSignalSpy>
#include <QTest>

#include "Variants.hpp"
#include "e2e/AppSession.hpp"
#include "e2e/EndToEndServer.hpp"

namespace photobook::e2e
{

namespace
{

template <typename T> std::optional<T> answerOf(QFuture<T> future)
{
    if (!QTest::qWaitFor([&future]() { return future.isFinished(); }, answerTimeout))
    {
        return std::nullopt;
    }

    return future.result();
}

}  // namespace

// Two linked photos: one tile in the library, both in the viewer's variants
class TestEndToEndVariants : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();

    void showsLinkedPhotosAsOneUntilUnlinked();
    void linksTheFilesOfAnUpload();

private:
    std::optional<EndToEndServer> m_server;
};

void TestEndToEndVariants::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
    m_server = EndToEndServer::fromEnvironment();
    if (!m_server.has_value())
    {
        QSKIP("No server: run tests/e2e/run_end_to_end_tests.py");
    }
}

void TestEndToEndVariants::showsLinkedPhotosAsOneUntilUnlinked()
{
    const QString search = QStringLiteral("general:e2e_variant");
    AppSession session;
    QVERIFY(session.logIn(*m_server, userName));
    for (const QString& stem : {QStringLiteral("e2e_colour"), QStringLiteral("e2e_grey")})
    {
        const auto [state, message] =
            session.upload(session.newSampleImage(stem), {{QStringLiteral("general"), QStringLiteral("e2e_variant")}});
        QVERIFY2(state == uploader::Uploader::FileState::Uploaded, qPrintable(message));
    }

    QList<server_client::Media> found = session.search(search);
    QCOMPARE(found.size(), 2);
    QCOMPARE(found.first().variantCount, 0);
    const int colourId = found.at(found.first().originalFilename.startsWith(QLatin1String("e2e_colour")) ? 0 : 1).id;
    const int greyId = found.first().id == colourId ? found.last().id : found.first().id;

    const auto linked = answerOf(session.connection().loggedInClient()->linkVariants({colourId, greyId}));

    QVERIFY(linked.has_value() && linked->has_value());
    found = session.search(search);
    QCOMPARE(found.size(), 1);
    QCOMPARE(found.first().id, colourId);
    QCOMPARE(found.first().variantCount, 2);

    library::Library list(&session.connection());
    list.search(search);
    QTRY_COMPARE_WITH_TIMEOUT(list.count(), 1, answerTimeout);
    library::Variants variants(&session.connection());
    connect(&variants, &library::Variants::regrouped, &list, &library::Library::placeVariants);
    QSignalSpy placed(&list, &library::Library::variantsPlaced);
    variants.setMedia(found.first());
    QTRY_COMPARE_WITH_TIMEOUT(variants.count(), 2, answerTimeout);

    variants.putFirst(1);

    QTRY_COMPARE_WITH_TIMEOUT(placed.size(), 1, answerTimeout);
    QCOMPARE(list.count(), 1);
    QCOMPARE(list.mediaAt(0)->id, greyId);
    QCOMPARE(variants.currentRow(), 1);

    variants.unlink(1);

    QTRY_COMPARE_WITH_TIMEOUT(placed.size(), 2, answerTimeout);
    QCOMPARE(variants.count(), 0);
    QCOMPARE(list.count(), 2);
    QCOMPARE(list.mediaAt(0)->variantCount, 0);
    QCOMPARE(session.search(search).size(), 2);
}

// One of them is on the server already: it gets the upload's tag and is linked too.
void TestEndToEndVariants::linksTheFilesOfAnUpload()
{
    const QString tag = QStringLiteral("e2e_uploaded_variant");
    AppSession session;
    QVERIFY(session.logIn(*m_server, userName));
    const QString knownFile = session.newSampleImage(QStringLiteral("e2e_known"));
    const auto [state, message] = session.upload(knownFile, {});
    QVERIFY2(state == uploader::Uploader::FileState::Uploaded, qPrintable(message));

    uploader::Uploader& uploader = session.uploader();
    uploader.addFiles(
        {QUrl::fromLocalFile(session.newSampleImage(QStringLiteral("e2e_newer"))), QUrl::fromLocalFile(knownFile)});
    QVERIFY(session.uploadTagEditor().addTag(QStringLiteral("general"), tag));
    uploader.setLinkAsVariants(true);
    QSignalSpy finished(&uploader, &uploader::Uploader::finished);
    uploader.start();
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, answerTimeout);

    QCOMPARE(uploader.outcomeLinkProblem(), QString());
    QCOMPARE(uploader.outcomeAlreadyThere(), 1);
    const QList<server_client::Media> found = session.search(QStringLiteral("general:") + tag);
    QCOMPARE(fileNamesOf(found), QStringList{QStringLiteral("e2e_newer.png")});  // the first in the list
    QCOMPARE(found.first().variantCount, 2);
}

}  // namespace photobook::e2e

QTEST_GUILESS_MAIN(photobook::e2e::TestEndToEndVariants)

#include "TestEndToEndVariants.moc"
