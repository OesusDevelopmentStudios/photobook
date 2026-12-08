/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "utils/FreeFilePath.hpp"

namespace photobook::utils
{

class TestFreeFilePath : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void keepsAFreeName();
    void numbersATakenNameBeforeItsSuffix();
    void skipsANameAFileOnItsWayHolds();
    void countsABrokenLinkAsTaken();

private:
    void writeFile(const QString& name);
    QString pathOf(const QString& name) const;

    std::unique_ptr<QTemporaryDir> m_folder;
};

void TestFreeFilePath::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
}

void TestFreeFilePath::keepsAFreeName()
{
    QCOMPARE(freeFilePath(m_folder->path(), QStringLiteral("beach.jpg")), pathOf(QStringLiteral("beach.jpg")));
}

void TestFreeFilePath::numbersATakenNameBeforeItsSuffix()
{
    writeFile(QStringLiteral("beach.jpg"));
    writeFile(QStringLiteral("beach (2).jpg"));
    writeFile(QStringLiteral("notes"));

    QCOMPARE(freeFilePath(m_folder->path(), QStringLiteral("beach.jpg")), pathOf(QStringLiteral("beach (3).jpg")));
    QCOMPARE(freeFilePath(m_folder->path(), QStringLiteral("notes")), pathOf(QStringLiteral("notes (2)")));
}

void TestFreeFilePath::skipsANameAFileOnItsWayHolds()
{
    writeFile(QStringLiteral("walk.mp4.part"));

    QCOMPARE(freeFilePath(m_folder->path(), QStringLiteral("walk.mp4")), pathOf(QStringLiteral("walk (2).mp4")));
}

void TestFreeFilePath::countsABrokenLinkAsTaken()
{
    QVERIFY(QFile::link(pathOf(QStringLiteral("gone.jpg")), pathOf(QStringLiteral("lake.jpg"))));

    QCOMPARE(freeFilePath(m_folder->path(), QStringLiteral("lake.jpg")), pathOf(QStringLiteral("lake (2).jpg")));
}

void TestFreeFilePath::writeFile(const QString& name)
{
    QFile file(pathOf(name));
    QVERIFY(file.open(QIODevice::WriteOnly));
}

QString TestFreeFilePath::pathOf(const QString& name) const
{
    return QDir(m_folder->path()).filePath(name);
}

}  // namespace photobook::utils

QTEST_GUILESS_MAIN(photobook::utils::TestFreeFilePath)

#include "TestFreeFilePath.moc"
