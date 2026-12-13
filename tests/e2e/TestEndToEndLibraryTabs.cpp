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

const QString coast = QStringLiteral("general:tabs_coast");
const QString fog = QStringLiteral("general:tabs_fog");

}  // namespace

// Searches inside a library tab's query, through a real server: two coast images, one of them in fog. The tabs live on
// this computer; the server's hidden filters belong to older apps, and this one ignores them. The filters belong to
// the user, whom the other end-to-end tests share, so each test leaves none behind.
class TestEndToEndLibraryTabs : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();

    void leavesOutWhatTheTabLeavesOut();
    void showsOnlyWhatTheTabShows();
    void appliesTheTabAlsoToASearchForALeftOutTag();
    void ignoresTheHiddenFiltersOfOlderApps();

private:
    std::optional<EndToEndServer> m_server;
    std::unique_ptr<AppSession> m_session;
};

void TestEndToEndLibraryTabs::initTestCase()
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
        {QStringLiteral("tabs_coast_in_fog"), {QStringLiteral("tabs_coast"), QStringLiteral("tabs_fog")}},
        {QStringLiteral("tabs_coast_in_sun"), {QStringLiteral("tabs_coast")}},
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
}

void TestEndToEndLibraryTabs::init()
{
    m_session = std::make_unique<AppSession>();
    QVERIFY2(m_session->logIn(*m_server, userName), qPrintable(m_session->connection().errorMessage()));
}

void TestEndToEndLibraryTabs::cleanup()
{
    QVERIFY2(m_session->saveHiddenFilters({}), qPrintable(m_session->hiddenFilterError()));
}

void TestEndToEndLibraryTabs::leavesOutWhatTheTabLeavesOut()
{
    m_session->setTabQuery(QLatin1Char('-') + fog);

    QCOMPARE(fileNamesOf(m_session->search(coast)), QStringList{QStringLiteral("tabs_coast_in_sun.png")});
    QVERIFY2(m_session->effectiveQuery().contains(QStringLiteral("-general:tabs_fog")),
             qPrintable(m_session->effectiveQuery()));
}

void TestEndToEndLibraryTabs::showsOnlyWhatTheTabShows()
{
    m_session->setTabQuery(QStringLiteral("(%1|general:tabs_nothing_has_it)").arg(fog));

    QCOMPARE(fileNamesOf(m_session->search(coast)), QStringList{QStringLiteral("tabs_coast_in_fog.png")});
    QVERIFY2(m_session->libraryError().isEmpty(), qPrintable(m_session->libraryError()));
}

// Unlike a hidden filter, which a search naming its tag lifted: the tab always applies.
void TestEndToEndLibraryTabs::appliesTheTabAlsoToASearchForALeftOutTag()
{
    m_session->setTabQuery(QLatin1Char('-') + fog);

    QVERIFY(m_session->search(fog).isEmpty());
    QVERIFY2(m_session->libraryError().isEmpty(), qPrintable(m_session->libraryError()));
}

void TestEndToEndLibraryTabs::ignoresTheHiddenFiltersOfOlderApps()
{
    QVERIFY2(m_session->saveHiddenFilters({fog}), qPrintable(m_session->hiddenFilterError()));

    QCOMPARE(sortedFileNamesOf(m_session->search(coast)),
             QStringList({QStringLiteral("tabs_coast_in_fog.png"), QStringLiteral("tabs_coast_in_sun.png")}));
}

}  // namespace photobook::e2e

QTEST_GUILESS_MAIN(photobook::e2e::TestEndToEndLibraryTabs)

#include "TestEndToEndLibraryTabs.moc"
