/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QMimeDatabase>
#include <QTemporaryDir>
#include <QTest>

#include "ImageLoader.hpp"
#include "ImageLoaderFactory.hpp"

namespace
{

// Formats whose plugin depends on codecs not every system has. HEIF needs an HEVC decoder,
// which some distributions leave out for patent reasons (the Flatpak runtime has one).
const QStringList optionalMimeTypes{QStringLiteral("image/heif")};

QStringList mimeTypesInDesktopFile()
{
    QFile desktopFile(QStringLiteral(DESKTOP_FILE));
    if (!desktopFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        qFatal("Cannot open %s", DESKTOP_FILE);
    }

    const QString mimeTypeKey = QStringLiteral("MimeType=");
    while (!desktopFile.atEnd())
    {
        const QString line = QString::fromUtf8(desktopFile.readLine()).trimmed();
        if (line.startsWith(mimeTypeKey))
        {
            return line.mid(mimeTypeKey.size()).split(QLatin1Char(';'), Qt::SkipEmptyParts);
        }
    }

    return {};
}

bool isReadable(const QString& mimeType)
{
    return QImageReader::supportedMimeTypes().contains(mimeType.toUtf8());
}

// Names as the MIME database knows them best, aliases resolved
QStringList canonicalNames(const QStringList& mimeTypes)
{
    const QMimeDatabase mimeDatabase;
    QStringList names;
    for (const QString& mimeType : mimeTypes)
    {
        names.append(mimeDatabase.mimeTypeForName(mimeType).name());
    }

    return names;
}

}  // namespace

namespace photobook::image_loader
{

// Checks that the app can open every image and video type it registers for in the .desktop file.
class TestDesktopFile : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();

    void listsImageTypes();
    void listsFolders();
    void opensEveryListedImageType_data();
    void opensEveryListedImageType();
    void playsEveryListedVideoType_data();
    void playsEveryListedVideoType();
    void listsEveryVideoTypeTheAppPlays_data();
    void listsEveryVideoTypeTheAppPlays();

private:
    std::unique_ptr<ImageLoader> m_imageLoader;
    QTemporaryDir m_temporaryDir;
};

void TestDesktopFile::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
    QVERIFY(m_temporaryDir.isValid());
    m_imageLoader = createImageLoader();
}

void TestDesktopFile::listsImageTypes()
{
    QVERIFY(mimeTypesInDesktopFile().contains(QStringLiteral("image/jpeg")));
}

// So that Dolphin offers "Open with Photobook" on folders too
void TestDesktopFile::listsFolders()
{
    QVERIFY(mimeTypesInDesktopFile().contains(QStringLiteral("inode/directory")));
}

void TestDesktopFile::opensEveryListedImageType_data()
{
    QTest::addColumn<QString>("mimeType");

    for (const QString& mimeType : mimeTypesInDesktopFile())
    {
        if (mimeType.startsWith(QLatin1String("image/")))
        {
            QTest::newRow(qPrintable(mimeType)) << mimeType;
        }
    }
}

void TestDesktopFile::opensEveryListedImageType()
{
    QFETCH(QString, mimeType);
    if (!isReadable(mimeType) && optionalMimeTypes.contains(mimeType))
    {
        QSKIP("The image plugin for this optional type is not available on this system");
    }

    QVERIFY2(isReadable(mimeType), "No Qt image plugin reads this type");

    // Round trip through ImageLoader, for types Qt can also write.
    const QList<QByteArray> writerFormats = QImageWriter::imageFormatsForMimeType(mimeType.toUtf8());
    if (writerFormats.isEmpty())
    {
        QSKIP("Qt cannot write this type, so no test image can be generated");
    }

    const QString suffix = QMimeDatabase().mimeTypeForName(mimeType).preferredSuffix();
    QImageWriter writer(m_temporaryDir.filePath(QStringLiteral("image.") + suffix), writerFormats.first());
    QImage image(QSize(8, 6), QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    QVERIFY2(writer.write(image), qPrintable(writer.errorString()));

    const auto result = m_imageLoader->loadInfo(writer.fileName());

    if (!result.has_value())
    {
        QFAIL(qPrintable(describeError(result.error())));
    }

    QCOMPARE(result->displaySize, QSize(8, 6));
    QCOMPARE(result->mimeType, mimeType);
}

void TestDesktopFile::playsEveryListedVideoType_data()
{
    QTest::addColumn<QString>("mimeType");
    for (const QString& mimeType : mimeTypesInDesktopFile())
    {
        if (mimeType.startsWith(QLatin1String("video/")))
        {
            QTest::newRow(qPrintable(mimeType)) << mimeType;
        }
    }
}

void TestDesktopFile::playsEveryListedVideoType()
{
    QFETCH(QString, mimeType);
    const QMimeType type = QMimeDatabase().mimeTypeForName(mimeType);
    QVERIFY2(type.isValid(), "The MIME database does not know this type");
    QVERIFY2(isVideoType(type), "The app does not play this type");
}

// The containers the library server imports
void TestDesktopFile::listsEveryVideoTypeTheAppPlays_data()
{
    QTest::addColumn<QString>("fileName");
    for (const char* extension : {"mp4", "m4v", "mov", "webm", "mkv", "avi"})
    {
        QTest::newRow(extension) << QStringLiteral("clip.") + QLatin1StringView(extension);
    }
}

void TestDesktopFile::listsEveryVideoTypeTheAppPlays()
{
    QFETCH(QString, fileName);
    const QMimeType type = QMimeDatabase().mimeTypeForFile(fileName, QMimeDatabase::MatchExtension);
    QVERIFY2(isVideoType(type), qPrintable(type.name()));
    QVERIFY2(canonicalNames(mimeTypesInDesktopFile()).contains(type.name()), qPrintable(type.name()));
}

}  // namespace photobook::image_loader

QTEST_GUILESS_MAIN(photobook::image_loader::TestDesktopFile)

#include "TestDesktopFile.moc"
