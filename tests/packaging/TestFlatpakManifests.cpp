/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <QFile>
#include <QRegularExpression>
#include <QTest>

namespace
{

const QString releaseManifest = QStringLiteral("io.github.oesusdevelopmentstudios.photobook.yml");
const QString developmentManifest = QStringLiteral("io.github.oesusdevelopmentstudios.photobook.Devel.yml");

QStringList linesOf(const QString& manifestName)
{
    QFile manifest(QStringLiteral(FLATPAK_DIR "/") + manifestName);
    if (!manifest.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        qFatal("Cannot open %s", qPrintable(manifest.fileName()));
    }

    return QString::fromUtf8(manifest.readAll()).split(QLatin1Char('\n'));
}

// The entries of the top-level key's list, without comments
QStringList listOf(const QStringList& lines, const QString& key)
{
    const QRegularExpression entry(QStringLiteral("^\\s+-\\s+(\\S+)"));
    QStringList entries;
    bool inList = false;
    for (const QString& line : lines)
    {
        if (line == key + QLatin1Char(':'))
        {
            inList = true;
            continue;
        }

        const bool nextKey = !line.isEmpty() && !line.front().isSpace() && !line.startsWith(QLatin1Char('#'));
        if (inList && nextKey)
        {
            break;
        }

        const QRegularExpressionMatch match = entry.match(line);
        if (inList && match.hasMatch())
        {
            entries.append(match.captured(1));
        }
    }

    return entries;
}

QString valueOf(const QStringList& lines, const QString& key)
{
    const QString prefix = key + QStringLiteral(": ");
    for (const QString& line : lines)
    {
        if (line.startsWith(prefix))
        {
            return line.mid(prefix.size()).trimmed();
        }
    }

    return {};
}

}  // namespace

namespace photobook
{

// The release app and Photobook Dev are built from two manifests; the development app must run in the same sandbox
// as the release, or a live check could pass in one and fail in the other.
class TestFlatpakManifests : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void givesBothAppsTheSamePermissions();
    void namesEachAppAsCMakeDoes();
};

void TestFlatpakManifests::givesBothAppsTheSamePermissions()
{
    const QStringList releasePermissions = listOf(linesOf(releaseManifest), QStringLiteral("finish-args"));

    QVERIFY(releasePermissions.contains(QStringLiteral("--socket=wayland")));  // the list was found
    QCOMPARE(listOf(linesOf(developmentManifest), QStringLiteral("finish-args")), releasePermissions);
}

void TestFlatpakManifests::namesEachAppAsCMakeDoes()
{
    const QStringList release = linesOf(releaseManifest);
    const QStringList development = linesOf(developmentManifest);

    QCOMPARE(valueOf(release, QStringLiteral("id")), QStringLiteral("io.github.oesusdevelopmentstudios.photobook"));
    QCOMPARE(valueOf(release, QStringLiteral("command")), QStringLiteral("photobook"));
    QCOMPARE(valueOf(development, QStringLiteral("id")),
             QStringLiteral("io.github.oesusdevelopmentstudios.photobook.Devel"));
    QCOMPARE(valueOf(development, QStringLiteral("command")), QStringLiteral("photobook-dev"));
    QVERIFY(development.contains(QStringLiteral("      - -DPHOTOBOOK_DEVEL=ON")));
    QVERIFY(!release.join(QLatin1Char('\n')).contains(QStringLiteral("PHOTOBOOK_DEVEL")));
}

}  // namespace photobook

QTEST_GUILESS_MAIN(photobook::TestFlatpakManifests)

#include "TestFlatpakManifests.moc"
