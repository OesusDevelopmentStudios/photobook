/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <KAboutData>
#include <KLocalizedString>
#include <QCoreApplication>
#include <QTest>

#include "utils/AppIdentity.hpp"

namespace photobook::utils
{

// Checks that registerApplicationIdentity() hands the right identity to KDE and Qt, the release app's or the
// development app's as the build is configured. Mistakes here are easy to miss by hand: a wrong desktop file name
// only shows up as a missing window icon under Wayland, a wrong translation domain only as an untranslated user
// interface.
class TestAppIdentity : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();

    void registersTheIdentity_data();
    void registersTheIdentity();
    void declaresGplVersion3OrLater();
};

void TestAppIdentity::initTestCase()
{
    registerApplicationIdentity();
}

// The values are read here, after initTestCase() registered them.
void TestAppIdentity::registersTheIdentity_data()
{
    QTest::addColumn<QString>("actual");
    QTest::addColumn<QString>("expected");

    // The same catalogue in a development build
    QTest::newRow("setsTranslationDomain")
        << QString::fromLatin1(KLocalizedString::applicationDomain()) << QStringLiteral("photobook");
    QTest::newRow("registersComponentNameWithQt")
        << QCoreApplication::applicationName() << QStringLiteral(EXPECTED_COMPONENT_NAME);
    QTest::newRow("registersDisplayName")
        << KAboutData::applicationData().displayName() << QStringLiteral(EXPECTED_DISPLAY_NAME);
    QTest::newRow("registersProjectVersion")
        << QCoreApplication::applicationVersion() << QStringLiteral(EXPECTED_VERSION);
    QTest::newRow("usesApplicationIdAsDesktopFileName")
        << KAboutData::applicationData().desktopFileName() << QStringLiteral(EXPECTED_APP_ID);
    QTest::newRow("linksToTheProject") << KAboutData::applicationData().homepage()
                                       << QStringLiteral("https://github.com/OesusDevelopmentStudios/photobook");
    QTest::newRow("takesBugsOnGitHub") << KAboutData::applicationData().bugAddress()
                                       << QStringLiteral("https://github.com/OesusDevelopmentStudios/photobook/issues");
    const QList<KAboutPerson> authors = KAboutData::applicationData().authors();
    QTest::newRow("namesTheOrganizationAsTheOnlyAuthor")
        << (authors.size() == 1 ? authors.first().name() : QString()) << QStringLiteral("OesusDevelopmentStudios");
    QTest::newRow("usesOwnOrganizationDomain")
        << KAboutData::applicationData().organizationDomain() << QStringLiteral("oesusdevelopmentstudios.github.io");
}

void TestAppIdentity::registersTheIdentity()
{
    QFETCH(QString, actual);
    QFETCH(QString, expected);

    QCOMPARE(actual, expected);
}

void TestAppIdentity::declaresGplVersion3OrLater()
{
    const auto licenses = KAboutData::applicationData().licenses();

    QCOMPARE(licenses.size(), 1);
    // KAboutLicense uses the older SPDX spelling "GPL-3.0+", which means the same as "GPL-3.0-or-later".
    QCOMPARE(licenses.first().spdx(), QStringLiteral("GPL-3.0+"));
}

}  // namespace photobook::utils

QTEST_GUILESS_MAIN(photobook::utils::TestAppIdentity)

#include "TestAppIdentity.moc"
