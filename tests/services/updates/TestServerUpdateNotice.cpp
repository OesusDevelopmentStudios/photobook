/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <QDateTime>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "ServerUpdateNotice.hpp"
#include "Settings.hpp"

namespace photobook::updates
{

namespace
{

const QUrl page(QStringLiteral("https://photos.example.org/admin/settings?section=updates"));

}  // namespace

class TestServerUpdateNotice : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void showsTheServersUpdate();
    void showsNothingWithoutOne();
    void goesWhenTheServerHasNoneAnyMore();
    void staysWhenTheInfoIsReadAgain();
    void showsAtMostOnceADay();
    void aDismissedVersionIsNotShownAgain();
    void saysWhenItStartsANewLine();

private:
    std::unique_ptr<ServerUpdateNotice> newNotice();  // as at the app's next start

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
};

void TestServerUpdateNotice::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
}

std::unique_ptr<ServerUpdateNotice> TestServerUpdateNotice::newNotice()
{
    return std::make_unique<ServerUpdateNotice>(m_settings.get());
}

void TestServerUpdateNotice::showsTheServersUpdate()
{
    auto notice = newNotice();
    QSignalSpy changed(notice.get(), &ServerUpdateNotice::changed);

    notice->offer(QStringLiteral("0.3.1"), true, page);

    QCOMPARE(changed.size(), 1);
    QCOMPARE(notice->version(), QStringLiteral("0.3.1"));
    QVERIFY(notice->sameLine());
    QCOMPARE(notice->pageUrl(), page);
}

void TestServerUpdateNotice::showsNothingWithoutOne()
{
    auto notice = newNotice();

    notice->offer({}, true, page);

    QVERIFY(notice->version().isEmpty());
    QVERIFY(!m_settings->lastServerUpdateNotice().has_value());  // nothing was shown: the day is not used up
}

void TestServerUpdateNotice::goesWhenTheServerHasNoneAnyMore()
{
    auto notice = newNotice();
    notice->offer(QStringLiteral("0.3.1"), true, page);

    notice->offer({}, true, page);  // updated meanwhile

    QVERIFY(notice->version().isEmpty());
}

void TestServerUpdateNotice::staysWhenTheInfoIsReadAgain()
{
    auto notice = newNotice();
    notice->offer(QStringLiteral("0.3.1"), true, page);

    notice->offer(QStringLiteral("0.3.1"), true, page);  // e.g. after logging in again, the same day

    QCOMPARE(notice->version(), QStringLiteral("0.3.1"));
}

void TestServerUpdateNotice::showsAtMostOnceADay()
{
    newNotice()->offer(QStringLiteral("0.3.1"), true, page);

    auto sameDay = newNotice();
    sameDay->offer(QStringLiteral("0.3.1"), true, page);
    QVERIFY(sameDay->version().isEmpty());

    m_settings->setLastServerUpdateNotice(QDateTime::currentDateTimeUtc().addSecs(-25 * 3600));
    auto nextDay = newNotice();
    nextDay->offer(QStringLiteral("0.3.1"), true, page);
    QCOMPARE(nextDay->version(), QStringLiteral("0.3.1"));
}

void TestServerUpdateNotice::aDismissedVersionIsNotShownAgain()
{
    auto notice = newNotice();
    notice->offer(QStringLiteral("0.3.1"), true, page);

    notice->dismiss();

    QVERIFY(notice->version().isEmpty());
    QCOMPARE(m_settings->dismissedServerVersion(), QStringLiteral("0.3.1"));
    m_settings->setLastServerUpdateNotice(QDateTime::currentDateTimeUtc().addDays(-2));
    auto later = newNotice();
    later->offer(QStringLiteral("0.3.1"), true, page);
    QVERIFY(later->version().isEmpty());
    later->offer(QStringLiteral("0.3.2"), true, page);  // a newer one is shown
    QCOMPARE(later->version(), QStringLiteral("0.3.2"));
}

void TestServerUpdateNotice::saysWhenItStartsANewLine()
{
    auto notice = newNotice();

    notice->offer(QStringLiteral("0.4.0"), false, page);

    QVERIFY(!notice->sameLine());
}

}  // namespace photobook::updates

QTEST_GUILESS_MAIN(photobook::updates::TestServerUpdateNotice)
#include "TestServerUpdateNotice.moc"
