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
// this computer; the server's hidden filters belong to older apps: this one ignores them, but carries them over once
// into the first tab. The filters belong to the user, whom the other end-to-end tests share, so each test leaves none
// behind.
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
    void carriesTheHiddenFiltersOverIntoTheFirstTab();
    void endsTheLoginOfTheOlderApp();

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
    const QString error = m_session->saveHiddenFiltersAsAnOlderApp(*m_server, {});
    QVERIFY2(error.isEmpty(), qPrintable(error));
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
    const QString error = m_session->saveHiddenFiltersAsAnOlderApp(*m_server, {fog});
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QCOMPARE(sortedFileNamesOf(m_session->search(coast)),
             QStringList({QStringLiteral("tabs_coast_in_fog.png"), QStringLiteral("tabs_coast_in_sun.png")}));
}

// At the first login, once: what an older app hid, the first tab leaves out
void TestEndToEndLibraryTabs::carriesTheHiddenFiltersOverIntoTheFirstTab()
{
    const QString error = m_session->saveHiddenFiltersAsAnOlderApp(*m_server, {fog});
    QVERIFY2(error.isEmpty(), qPrintable(error));

    const std::optional<QString> query = m_session->carryOverHiddenFilters();

    QCOMPARE(query, QLatin1Char('-') + fog);
    m_session->setTabQuery(*query);
    QCOMPARE(fileNamesOf(m_session->search(coast)), QStringList{QStringLiteral("tabs_coast_in_sun.png")});
}

// A test helper's: it has its own login for each save, ended again, else the user's devices pile up.
void TestEndToEndLibraryTabs::endsTheLoginOfTheOlderApp()
{
    const auto deviceCount = [this]() {
        auto devices = m_session->connection().client()->devices();
        const bool answered = QTest::qWaitFor([&devices]() { return devices.isFinished(); }, answerTimeout);
        return answered && devices.result().has_value() ? devices.result()->size() : -1;
    };
    const qsizetype before = deviceCount();
    QVERIFY(before > 0);

    const QString error = m_session->saveHiddenFiltersAsAnOlderApp(*m_server, {fog});

    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(deviceCount(), before);
}

}  // namespace photobook::e2e

QTEST_GUILESS_MAIN(photobook::e2e::TestEndToEndLibraryTabs)

#include "TestEndToEndLibraryTabs.moc"
