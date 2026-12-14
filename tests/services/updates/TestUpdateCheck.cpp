/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <QDateTime>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "Settings.hpp"
#include "UpdateCheck.hpp"
#include "fakes/WebServer.hpp"
#include "hlp/ReleaseVersion.hpp"

namespace photobook::updates
{

namespace
{

const QByteArray latestPath = "/repos/OesusDevelopmentStudios/photobook/releases/latest";
const QUrl releasePage(QStringLiteral("https://github.com/OesusDevelopmentStudios/photobook/releases/tag/v0.3.1"));

QByteArray releaseAnswer(const QByteArray& tag, const QByteArray& page = releasePage.toEncoded())
{
    return fakes::webAnswer("application/json", R"({"tag_name": ")" + tag + R"(", "html_url": ")" + page + R"("})");
}

QDateTime daysAgo(double days)
{
    return QDateTime::currentDateTimeUtc().addSecs(static_cast<qint64>(-days * 24 * 3600));
}

}  // namespace

class TestUpdateCheck : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void comparesVersions_data();
    void comparesVersions();
    void offersANewerRelease();
    void asksWithTheAppsVersionOnly();
    void offersNothingForTheSameOrAnOlderRelease();
    void checksAtMostOnceADay();
    void aFailureIsSilentAndWaitsADay();
    void ignoresAnAnswerWithoutARelease_data();
    void ignoresAnAnswerWithoutARelease();
    void offersTheNoticeAtMostOnceADay();
    void aDismissedVersionIsNotOfferedAgain();
    void turnedOffItAsksNothingAndOffersNothing();
    void turningItOffTakesTheNoticeAway();

private:
    std::unique_ptr<UpdateCheck> startedCheck(const QString& currentVersion = QStringLiteral("0.3.0"));
    std::unique_ptr<UpdateCheck> startedWithoutAsking();

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::unique_ptr<fakes::WebServer> m_github;
};

void TestUpdateCheck::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_github = std::make_unique<fakes::WebServer>();
    m_github->answers[latestPath] = releaseAnswer("v0.3.1");
}

// Started as the app starts it, and its check of GitHub answered
std::unique_ptr<UpdateCheck> TestUpdateCheck::startedCheck(const QString& currentVersion)
{
    auto check =
        std::make_unique<UpdateCheck>(m_settings.get(), currentVersion, m_github->url(QString::fromLatin1(latestPath)));
    QSignalSpy checked(check.get(), &UpdateCheck::checked);
    check->start();
    if (!checked.wait(2000))
    {
        qWarning("the check got no answer in time");
    }

    return check;
}

// Started as the app starts it, when it should not ask GitHub: if it does anyway, the answer comes meanwhile and the
// tests count the request.
std::unique_ptr<UpdateCheck> TestUpdateCheck::startedWithoutAsking()
{
    auto check = std::make_unique<UpdateCheck>(
        m_settings.get(), QStringLiteral("0.3.0"), m_github->url(QString::fromLatin1(latestPath)));
    QSignalSpy checked(check.get(), &UpdateCheck::checked);
    check->start();
    checked.wait(100);
    return check;
}

void TestUpdateCheck::comparesVersions_data()
{
    QTest::addColumn<QString>("latest");
    QTest::addColumn<QString>("current");
    QTest::addColumn<bool>("newer");

    QTest::newRow("patch") << "v0.3.1" << "0.3.0" << true;
    QTest::newRow("minor") << "v0.4.0" << "0.3.9" << true;
    QTest::newRow("numbers, not text") << "v0.10.0" << "0.9.0" << true;
    QTest::newRow("the release after its build") << "v0.3.0" << "0.3.0.dev0" << true;
    QTest::newRow("the same") << "v0.3.0" << "0.3.0" << false;
    QTest::newRow("older") << "v0.2.0" << "0.3.0" << false;
    QTest::newRow("no version") << "latest" << "0.3.0" << false;
}

void TestUpdateCheck::comparesVersions()
{
    QFETCH(QString, latest);
    QFETCH(QString, current);
    QFETCH(bool, newer);

    QCOMPARE(isNewerVersion(latest, current), newer);
}

void TestUpdateCheck::offersANewerRelease()
{
    auto check = startedCheck();

    QCOMPARE(check->noticeVersion(), QStringLiteral("0.3.1"));
    QCOMPARE(check->releaseUrl(), releasePage);
    QCOMPARE(m_settings->latestAppVersion(), QStringLiteral("0.3.1"));
}

void TestUpdateCheck::asksWithTheAppsVersionOnly()
{
    startedCheck(QStringLiteral("0.3.0"));

    QCOMPARE(m_github->requests.size(), 1);
    const QByteArray request = m_github->requests.first().toLower();
    QVERIFY(request.startsWith(QByteArray("get " + latestPath.toLower() + " ")));
    QVERIFY(request.contains("\r\nuser-agent: photobook/0.3.0\r\n"));
    QVERIFY(!request.contains("authorization"));
    QVERIFY(!request.contains("cookie"));
}

void TestUpdateCheck::offersNothingForTheSameOrAnOlderRelease()
{
    m_github->answers[latestPath] = releaseAnswer("v0.3.0");

    QVERIFY(startedCheck(QStringLiteral("0.3.0"))->noticeVersion().isEmpty());
    m_settings->setLastUpdateCheck(daysAgo(2));
    QVERIFY(startedCheck(QStringLiteral("0.4.0"))->noticeVersion().isEmpty());
}

void TestUpdateCheck::checksAtMostOnceADay()
{
    startedCheck();
    startedWithoutAsking();
    m_settings->setLastUpdateCheck(daysAgo(0.9));
    startedWithoutAsking();
    QCOMPARE(m_github->requests.size(), 1);

    m_settings->setLastUpdateCheck(daysAgo(1.1));
    startedCheck();

    QCOMPARE(m_github->requests.size(), 2);
}

void TestUpdateCheck::aFailureIsSilentAndWaitsADay()
{
    m_github->answers.remove(latestPath);  // 404, as for a repository without releases

    auto check = startedCheck();

    QVERIFY(check->noticeVersion().isEmpty());
    QVERIFY(m_settings->lastUpdateCheck().has_value());
    QVERIFY(!m_settings->latestAppVersion().has_value());
    startedWithoutAsking();
    QCOMPARE(m_github->requests.size(), 1);
}

void TestUpdateCheck::ignoresAnAnswerWithoutARelease_data()
{
    QTest::addColumn<QByteArray>("answer");

    QTest::newRow("not JSON") << fakes::webAnswer("text/html", "<html>");
    QTest::newRow("no tag") << fakes::webAnswer("application/json", R"({"message": "rate limited"})");
    QTest::newRow("a page elsewhere") << releaseAnswer("v0.3.1", "https://elsewhere.example/v0.3.1");
    QTest::newRow("not https") << releaseAnswer("v0.3.1", "http://github.com/v0.3.1");
}

void TestUpdateCheck::ignoresAnAnswerWithoutARelease()
{
    QFETCH(QByteArray, answer);
    m_github->answers[latestPath] = answer;

    auto check = startedCheck();

    QVERIFY(check->noticeVersion().isEmpty());
    QVERIFY(!m_settings->latestAppVersion().has_value());
}

void TestUpdateCheck::offersTheNoticeAtMostOnceADay()
{
    startedCheck();

    QVERIFY(startedWithoutAsking()->noticeVersion().isEmpty());  // the same day: from the stored answer, not shown
    m_settings->setLastAppUpdateNotice(daysAgo(1.1));
    QCOMPARE(startedWithoutAsking()->noticeVersion(), QStringLiteral("0.3.1"));
    QCOMPARE(m_github->requests.size(), 1);
}

void TestUpdateCheck::aDismissedVersionIsNotOfferedAgain()
{
    auto check = startedCheck();
    QSignalSpy noticeChanged(check.get(), &UpdateCheck::noticeChanged);

    check->dismiss();

    QCOMPARE(noticeChanged.size(), 1);
    QVERIFY(check->noticeVersion().isEmpty());
    m_settings->setLastAppUpdateNotice(daysAgo(2));
    m_settings->setLastUpdateCheck(daysAgo(2));
    QVERIFY(startedCheck()->noticeVersion().isEmpty());

    m_github->answers[latestPath] = releaseAnswer("v0.3.2");  // a newer one still is offered
    m_settings->setLastUpdateCheck(daysAgo(2));
    QCOMPARE(startedCheck()->noticeVersion(), QStringLiteral("0.3.2"));
}

void TestUpdateCheck::turnedOffItAsksNothingAndOffersNothing()
{
    m_settings->setUpdateCheckEnabled(false);
    m_settings->setLatestAppRelease(QStringLiteral("0.3.1"), releasePage);  // known from before it was turned off

    auto check = startedWithoutAsking();

    QVERIFY(!check->isEnabled());
    QVERIFY(check->noticeVersion().isEmpty());
    QCOMPARE(m_github->requests.size(), 0);
}

void TestUpdateCheck::turningItOffTakesTheNoticeAway()
{
    auto check = startedCheck();
    QSignalSpy enabledChanged(check.get(), &UpdateCheck::enabledChanged);

    check->setEnabled(false);

    QCOMPARE(enabledChanged.size(), 1);
    QVERIFY(check->noticeVersion().isEmpty());
    QCOMPARE(m_settings->updateCheckEnabled(), false);
}

}  // namespace photobook::updates

QTEST_GUILESS_MAIN(photobook::updates::TestUpdateCheck)
#include "TestUpdateCheck.moc"
