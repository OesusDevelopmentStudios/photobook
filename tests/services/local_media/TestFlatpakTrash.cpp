/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "fakes/FakeTrash.hpp"
#include "hlp/FileLocation.hpp"
#include "impl/FlatpakTrash.hpp"

namespace photobook::local_media
{

namespace
{

const FileLocation onHome{.onHomeDevice = true, .inDocumentPortal = false};
const FileLocation onAnotherDrive{.onHomeDevice = false, .inDocumentPortal = false};
const FileLocation inDocumentPortal{.onHomeDevice = false, .inDocumentPortal = true};

}  // namespace

class TestFlatpakTrash : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void trashesThroughThePortal();
    void usesTheDrivesOwnTrashWhenThePortalRefuses();
    void tellsWhyTheDrivesOwnTrashFailed();
    void neverUsesTheSandboxTrashForAHomeFile();
    void explainsADocumentPortalFile();
    void refusesALinkWithoutAskingEitherTrash();
    void findsAHomeFileOnTheHomeDevice();

private:
    // The reason it was not trashed; empty if it was
    QString moveToTrash(const FileLocation& location, const QString& filePath = QStringLiteral("/media/beach.jpg"));

    std::shared_ptr<fakes::TrashCan> m_portal;
    std::shared_ptr<fakes::TrashCan> m_kio;
    QStringList m_located;
};

void TestFlatpakTrash::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

void TestFlatpakTrash::init()
{
    m_portal = std::make_shared<fakes::TrashCan>();
    m_kio = std::make_shared<fakes::TrashCan>();
    m_portal->refusal = QStringLiteral("The portal refused");
    m_kio->refusal = QStringLiteral("KIO refused");
    m_located.clear();
}

// The location stands in for the mount lookup.
QString TestFlatpakTrash::moveToTrash(const FileLocation& location, const QString& filePath)
{
    FlatpakTrash trash(std::make_unique<fakes::FakeTrash>(m_portal),
                       std::make_shared<fakes::FakeTrash>(m_kio),
                       [this, location](const QString& path) {
                           m_located.append(path);
                           return location;
                       });
    QFuture<std::expected<void, QString>> trashed = trash.moveToTrash(filePath);
    if (!QTest::qWaitFor([&] { return trashed.isFinished(); }))
    {
        return QStringLiteral("no answer");
    }

    return trashed.result().error_or(QString());
}

void TestFlatpakTrash::trashesThroughThePortal()
{
    QCOMPARE(moveToTrash(onAnotherDrive), QString());
    QCOMPARE(m_portal->files, QStringList{QStringLiteral("/media/beach.jpg")});
    QVERIFY(m_kio->files.isEmpty());
}

// The portal's own trash refuses a drive whose trash folders are not 0700, which the desktop leaves at 0755.
void TestFlatpakTrash::usesTheDrivesOwnTrashWhenThePortalRefuses()
{
    m_portal->works = false;

    QCOMPARE(moveToTrash(onAnotherDrive), QString());
    QCOMPARE(m_located, QStringList{QStringLiteral("/media/beach.jpg")});
    QCOMPARE(m_kio->files, QStringList{QStringLiteral("/media/beach.jpg")});
}

void TestFlatpakTrash::tellsWhyTheDrivesOwnTrashFailed()
{
    m_portal->works = false;
    m_kio->works = false;

    QCOMPARE(moveToTrash(onAnotherDrive), QStringLiteral("KIO refused"));
}

// In the sandbox, KIO's home trash is the app's own, which Dolphin never shows.
void TestFlatpakTrash::neverUsesTheSandboxTrashForAHomeFile()
{
    m_portal->works = false;

    QCOMPARE(moveToTrash(onHome), QStringLiteral("The portal refused"));
    QVERIFY(m_kio->files.isEmpty());
}

void TestFlatpakTrash::explainsADocumentPortalFile()
{
    m_portal->works = false;

    QVERIFY(moveToTrash(inDocumentPortal).contains(QStringLiteral("did not give the app the right")));
    QVERIFY(m_kio->files.isEmpty());
}

void TestFlatpakTrash::refusesALinkWithoutAskingEitherTrash()
{
    QTemporaryDir folder;
    const QString target = folder.filePath(QStringLiteral("beach.jpg"));
    const QString link = folder.filePath(QStringLiteral("link.jpg"));
    QFile file(target);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    QVERIFY(QFile::link(target, link));

    QVERIFY(moveToTrash(onAnotherDrive, link).contains(QStringLiteral("It is a link")));
    QVERIFY(m_portal->files.isEmpty());
    QVERIFY(m_kio->files.isEmpty());
}

// The real lookup; other drives and the document portal exist only on a real desktop (checked live).
void TestFlatpakTrash::findsAHomeFileOnTheHomeDevice()
{
    const FileLocation location = locateFile(QDir::homePath());

    QVERIFY(location.onHomeDevice);
    QVERIFY(!location.inDocumentPortal);
}

}  // namespace photobook::local_media

QTEST_GUILESS_MAIN(photobook::local_media::TestFlatpakTrash)

#include "TestFlatpakTrash.moc"
