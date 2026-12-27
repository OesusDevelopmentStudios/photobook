/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QBuffer>
#include <QClipboard>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QJsonDocument>
#include <QMimeData>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTransform>

#include <exiv2/exiv2.hpp>

#include "Connection.hpp"
#include "MediaActions.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "fakes/FakeFileManager.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/FakeTrash.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"
#include "hlp/PngChunks.hpp"

namespace photobook::media_actions
{

namespace
{

using connection::Connection;
using fakes::FakeServer;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString fileUrl = serverUrl + QStringLiteral("/api/v1/media/7/file");
const QString rotationUrl = serverUrl + QStringLiteral("/api/v1/media/7/rotation");

server_client::Media libraryMedia(server_client::MediaKind kind, const QString& mimeType)
{
    server_client::Media media;
    media.id = 7;
    media.mimeType = mimeType;
    media.mediaKind = kind;
    return media;
}

const server_client::Media libraryJpeg = libraryMedia(server_client::MediaKind::Image, QStringLiteral("image/jpeg"));
const server_client::Media libraryPng = libraryMedia(server_client::MediaKind::Image, QStringLiteral("image/png"));

QByteArray encodedImage(const char* format, const QSize& size = QSize(4, 3))
{
    QImage image(size, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, format);
    return bytes;
}

// Four differently coloured quarters, so that every turn and mirror shows
QImage quarteredImage()
{
    QImage image(QSize(64, 32), QImage::Format_RGB32);
    image.fill(Qt::red);
    for (int y = 0; y < image.height(); ++y)
    {
        for (int x = 0; x < image.width(); ++x)
        {
            const bool right = x >= image.width() / 2;
            const bool bottom = y >= image.height() / 2;
            image.setPixelColor(x, y, right ? (bottom ? Qt::blue : Qt::green) : (bottom ? Qt::yellow : Qt::red));
        }
    }

    return image;
}

void setOrientationTag(const QString& filePath, int orientation)
{
    const auto image = Exiv2::ImageFactory::open(QFile::encodeName(filePath).toStdString());
    image->readMetadata();
    image->exifData()["Exif.Image.Orientation"] = static_cast<std::uint16_t>(orientation);
    image->writeMetadata();
}

// The image as the viewer shows it: with its EXIF orientation applied
QImage shownImage(const QString& filePath)
{
    QImageReader reader(filePath);
    reader.setAutoTransform(true);
    return reader.read().convertToFormat(QImage::Format_RGB32);
}

QImage storedImage(const QString& filePath)
{
    QImageReader reader(filePath);
    reader.setAutoTransform(false);
    return reader.read().convertToFormat(QImage::Format_RGB32);
}

QByteArray contentOf(const QString& filePath)
{
    QFile file(filePath);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// The file with one more chunk, before the first of the type `before`
QByteArray withChunk(const QByteArray& png, const PngChunk& chunk, const char* before = "IDAT")
{
    QList<PngChunk> chunks = pngChunks(png).value();
    chunks.insert(std::ranges::find(chunks, QByteArray(before), &PngChunk::type), chunk);
    return pngFile(chunks);
}

QByteArray chunkData(const QByteArray& png, const char* type)
{
    for (const PngChunk& chunk : pngChunks(png).value())
    {
        if (chunk.type == type)
        {
            return chunk.data;
        }
    }

    return {};
}

// 2 × 2 black pixels of a colour type Qt does not write
QByteArray smallPng(char colourType, char bitDepth, int samples)
{
    const QByteArray size("\0\0\0\x02", 4);
    const QByteArray rows((1 + (2 * samples * bitDepth + 7) / 8) * 2, '\0');
    return pngFile({{"IHDR", size + size + bitDepth + colourType + QByteArray(3, '\0')},
                    {"IDAT", qCompress(rows).sliced(4)},  // without Qt's own length
                    {"IEND", {}}});
}

QByteArray bmpWithTransparency()
{
    QByteArray file;
    QDataStream stream(&file, QIODevice::WriteOnly);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream << quint8('B') << quint8('M') << quint32(138) << quint32(0) << quint32(122);      // the file, its pixels
    stream << quint32(108) << qint32(2) << qint32(2) << quint16(1) << quint16(32);           // 2 × 2, 32 bits
    stream << quint32(3) << quint32(16) << qint32(2835) << qint32(2835) << quint64(0);       // with the masks below
    stream << quint32(0xFF0000) << quint32(0xFF00) << quint32(0xFF) << quint32(0xFF000000);  // red, green, blue, alpha
    return file + "BGRs" + QByteArray(48, '\0') + QByteArray("\x01\x02\x03\x80").repeated(4);
}

QImage turned(const QImage& image, int clockwiseDegrees)
{
    return image.transformed(QTransform().rotate(clockwiseDegrees));
}

const QMimeData* clipboard()
{
    return QGuiApplication::clipboard()->mimeData();
}

bool clipboardHasImage()
{
    return clipboard() != nullptr && clipboard()->hasImage();  // an emptied clipboard may have no data at all
}

}  // namespace

// Runs on the offscreen platform, whose clipboard stays in the process; the file manager is a fake, so no window opens.
class TestMediaActions : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void copiesALocalImageWithItsFile();
    void keepsAJpegAsItIs();
    void reportsAFileThatIsNotAnImage();
    void reportsAMissingFile_data();
    void reportsAMissingFile();
    void copiesALocalVideoAsItsFile();
    void copiesALibraryImageOnceDownloaded();
    void reportsAFailedDownload();
    void doesNotCopyAVideoFromAnotherServer();
    void copiesALibraryImageFromAServerOnThisComputer();
    void copiesALibraryVideoFromAServerOnThisComputer();
    void sharesALocalFileAsItIs();
    void doesNotShareAFileThatIsGone();
    void sharesALibraryImageOnceDownloaded();
    void keepsSharedFilesApart();
    void sharesNothingThatDidNotArrive();
    void doesNotShareAVideoFromAnotherServer();
    void sharesLibraryMediaFromAServerOnThisComputer();
    void showsAFileInItsFolder();
    void movesAFileToTheTrash();
    void reportsAFileTheTrashRefuses();
    void reportsAFileThatIsGone();
    void reportsAFileManagerThatDoesNotOpen();

    void savesARotationInTheOrientationTag_data();
    void savesARotationInTheOrientationTag();
    void savesARotationOfAPngInItsPixels();
    void keepsWhatAPngSaysBesideItsPixels();
    void keepsThe16BitsOfAPng();
    void keepsTheResolutionOfABmp();
    void findsAnAnimatedPngByItsContent();
    void savesNoRotationThatWouldLoseSomething_data();
    void savesNoRotationThatWouldLoseSomething();
    void tellsWhichLocalFilesCanBeTurned_data();
    void tellsWhichLocalFilesCanBeTurned();
    void asksTheServerOnlyAboutPixels();
    void offersNoRotationTheServerDoesNotAllow_data();
    void offersNoRotationTheServerDoesNotAllow();
    void checksEachImageOnce();
    void ignoresAnAnswerAboutAnEarlierImage();
    void savesTheRotationOfALibraryImageOnTheServer();
    void reportsARotationTheServerRefuses();
    void asksForNothingAfterALogout();

private:
    QString writtenFile(const QString& name, const QByteArray& content) const;
    // Connects again, to a server that says it runs here with its library in this folder
    void connectToAServerOnThisComputer(const QString& libraryDir);

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::shared_ptr<fakes::FileManagerWindows> m_windows;
    std::shared_ptr<fakes::TrashCan> m_trashCan;
    std::unique_ptr<MediaActions> m_actions;
};

void TestMediaActions::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
    QStandardPaths::setTestModeEnabled(true);  // files kept for sharing
}

// Logged in from the last run; the clipboard empty
void TestMediaActions::init()
{
    QGuiApplication::clipboard()->clear();
    m_actions.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_windows = std::make_shared<fakes::FileManagerWindows>();
    m_trashCan = std::make_shared<fakes::TrashCan>();
    m_actions = std::make_unique<MediaActions>(m_connection.get(),
                                               std::make_unique<fakes::FakeFileManager>(m_windows),
                                               std::make_unique<fakes::FakeTrash>(m_trashCan));
}

void TestMediaActions::connectToAServerOnThisComputer(const QString& libraryDir)
{
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/server/local"),
                     fakes::jsonResponse(200, {{QStringLiteral("library_dir"), libraryDir}}));
    m_actions.reset();
    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl, QStringLiteral("9d623a36"));
    fakes::logIn(*m_connection);
    QTRY_COMPARE(m_connection->localLibraryDir(), libraryDir);
    m_actions = std::make_unique<MediaActions>(m_connection.get(),
                                               std::make_unique<fakes::FakeFileManager>(m_windows),
                                               std::make_unique<fakes::FakeTrash>(m_trashCan));
}

void TestMediaActions::copiesALocalImageWithItsFile()
{
    const QByteArray png = encodedImage("PNG");
    const QString filePath = writtenFile(QStringLiteral("beach.png"), png);
    QSignalSpy copied(m_actions.get(), &MediaActions::copied);

    m_actions->copyLocalFile(filePath);

    QCOMPARE(copied.size(), 1);
    QCOMPARE(copied.first().first().toBool(), false);
    QVERIFY(clipboardHasImage());
    QCOMPARE(qvariant_cast<QImage>(clipboard()->imageData()).size(), QSize(4, 3));
    QCOMPARE(clipboard()->data(QStringLiteral("image/png")), png);
    QCOMPARE(clipboard()->urls(), QList<QUrl>({QUrl::fromLocalFile(filePath)}));  // pasted in Dolphin: the file
    QCOMPARE(clipboard()->data(QStringLiteral("x-special/gnome-copied-files")),
             "copy\n" + QUrl::fromLocalFile(filePath).toEncoded());
}

// Not re-encoded, so nothing is lost
void TestMediaActions::keepsAJpegAsItIs()
{
    const QByteArray jpeg = encodedImage("JPEG");
    const QString filePath = writtenFile(QStringLiteral("beach.jpg"), jpeg);

    m_actions->copyLocalFile(filePath);

    QCOMPARE(clipboard()->data(QStringLiteral("image/jpeg")), jpeg);
}

void TestMediaActions::reportsAFileThatIsNotAnImage()
{
    const QString filePath = writtenFile(QStringLiteral("notes.png"), "Not a picture at all.");
    QSignalSpy copied(m_actions.get(), &MediaActions::copied);
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->copyLocalFile(filePath);

    QCOMPARE(failed.size(), 1);
    QVERIFY(!failed.first().first().toString().isEmpty());
    QCOMPARE(copied.size(), 0);
    QVERIFY(!clipboardHasImage());
}

void TestMediaActions::reportsAMissingFile_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QString>("kind");  // as the message names it

    QTest::newRow("image") << QStringLiteral("gone.png") << QStringLiteral("image");
    QTest::newRow("video") << QStringLiteral("gone.mp4") << QStringLiteral("video");
}

void TestMediaActions::reportsAMissingFile()
{
    QFETCH(QString, fileName);
    QFETCH(QString, kind);
    QSignalSpy copied(m_actions.get(), &MediaActions::copied);
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->copyLocalFile(m_folder->filePath(fileName));

    QCOMPARE(failed.size(), 1);
    QVERIFY(failed.first().first().toString().contains(kind));
    QCOMPARE(copied.size(), 0);
    QVERIFY(!clipboardHasImage());
    QVERIFY(clipboard() == nullptr || clipboard()->urls().isEmpty());
}

// Only the file's URL: a video has no image to paste, and its file may be large.
void TestMediaActions::copiesALocalVideoAsItsFile()
{
    const QString filePath = writtenFile(QStringLiteral("beach walk.mp4"),
                                         QByteArray("\0\0\0\x18"
                                                    "ftypmp42",
                                                    12));
    QSignalSpy copied(m_actions.get(), &MediaActions::copied);
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->copyLocalFile(filePath);

    QCOMPARE(failed.size(), 0);
    QCOMPARE(copied.size(), 1);
    QCOMPARE(copied.first().first().toBool(), true);
    QVERIFY(!clipboardHasImage());
    QCOMPARE(clipboard()->urls(), QList<QUrl>({QUrl::fromLocalFile(filePath)}));
    QCOMPARE(clipboard()->data(QStringLiteral("x-special/gnome-copied-files")),
             "copy\n" + QUrl::fromLocalFile(filePath).toEncoded());  // the space as %20
}

void TestMediaActions::copiesALibraryImageOnceDownloaded()
{
    const QByteArray jpeg = encodedImage("JPEG", QSize(6, 2));
    m_server->answer("GET", fileUrl, fakes::response(200, jpeg));
    m_server->holdAnswers = true;
    QSignalSpy copied(m_actions.get(), &MediaActions::copied);

    m_actions->copyLibraryMedia(libraryJpeg);

    QVERIFY(m_actions->isBusy());
    m_actions->copyLibraryMedia(libraryJpeg);  // a second Ctrl+C meanwhile: one download
    QTRY_COMPARE(m_server->requestsTo("GET", fileUrl).size(), 1);
    m_server->releaseAnswers();
    QTRY_COMPARE(copied.size(), 1);
    QVERIFY(!m_actions->isBusy());
    QCOMPARE(qvariant_cast<QImage>(clipboard()->imageData()).size(), QSize(6, 2));
    QCOMPARE(clipboard()->data(QStringLiteral("image/jpeg")), jpeg);
    QVERIFY(clipboard()->urls().isEmpty());  // no file on this computer
}

void TestMediaActions::reportsAFailedDownload()
{
    m_server->answer(
        "GET", fileUrl, fakes::response(404, R"({"type":"t","title":"Media not found","status":404,"code":"not_found",
                                              "detail":"It was deleted."})"));
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->copyLibraryMedia(libraryJpeg);

    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().first().toString(),
             QStringLiteral("The image could not be downloaded: Media not found. It was deleted."));
    QVERIFY(!m_actions->isBusy());
    QVERIFY(!clipboardHasImage());
}

void TestMediaActions::doesNotCopyAVideoFromAnotherServer()
{
    m_server->answer("GET", fileUrl, fakes::response(200, QByteArray("video")));
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->copyLibraryMedia(libraryMedia(server_client::MediaKind::Video, QStringLiteral("video/mp4")));

    QVERIFY(!m_actions->isBusy());
    QCOMPARE(m_server->requestsTo("GET", fileUrl).size(), 0);
    QCOMPARE(failed.size(), 0);
}

// Read from the library folder, not downloaded, and with its URL: pasted in Dolphin, the file
void TestMediaActions::copiesALibraryImageFromAServerOnThisComputer()
{
    const QByteArray png = encodedImage("PNG", QSize(5, 2));
    const QString filePath = writtenFile(QStringLiteral("library/2026/beach.png"), png);
    connectToAServerOnThisComputer(m_folder->filePath(QStringLiteral("library")));
    server_client::Media media = libraryMedia(server_client::MediaKind::Image, QStringLiteral("image/png"));
    media.storagePath = QStringLiteral("2026/beach.png");
    QSignalSpy copied(m_actions.get(), &MediaActions::copied);

    m_actions->copyLibraryMedia(media);

    QCOMPARE(copied.size(), 1);
    QCOMPARE(qvariant_cast<QImage>(clipboard()->imageData()).size(), QSize(5, 2));
    QCOMPARE(clipboard()->data(QStringLiteral("image/png")), png);
    QCOMPARE(clipboard()->urls(), QList<QUrl>({QUrl::fromLocalFile(filePath)}));
    QCOMPARE(m_server->requestsTo("GET", fileUrl).size(), 0);
}

void TestMediaActions::copiesALibraryVideoFromAServerOnThisComputer()
{
    const QString filePath = writtenFile(QStringLiteral("library/2026/walk.mp4"),
                                         QByteArray("\0\0\0\x18"
                                                    "ftypmp42",
                                                    12));
    connectToAServerOnThisComputer(m_folder->filePath(QStringLiteral("library")));
    server_client::Media media = libraryMedia(server_client::MediaKind::Video, QStringLiteral("video/mp4"));
    media.storagePath = QStringLiteral("2026/walk.mp4");
    QSignalSpy copied(m_actions.get(), &MediaActions::copied);

    m_actions->copyLibraryMedia(media);

    QCOMPARE(copied.size(), 1);
    QCOMPARE(copied.first().first().toBool(), true);
    QCOMPARE(clipboard()->urls(), QList<QUrl>({QUrl::fromLocalFile(filePath)}));
    QCOMPARE(m_server->requestsTo("GET", fileUrl).size(), 0);
}

void TestMediaActions::movesAFileToTheTrash()
{
    const QString filePath = writtenFile(QStringLiteral("beach.png"), encodedImage("PNG"));
    QSignalSpy moved(m_actions.get(), &MediaActions::movedToTrash);

    m_actions->moveToTrash(filePath);

    QTRY_COMPARE(moved.size(), 1);
    QCOMPARE(moved.first().first().toString(), filePath);
    QCOMPARE(m_trashCan->files, QStringList{filePath});
}

void TestMediaActions::reportsAFileTheTrashRefuses()
{
    m_trashCan->works = false;
    m_trashCan->refusal = QStringLiteral("It is a link; neither it nor its target was moved.");
    QSignalSpy moved(m_actions.get(), &MediaActions::movedToTrash);
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->moveToTrash(m_folder->filePath(QStringLiteral("link.png")));

    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().first().toString(),
             QStringLiteral("It was not moved to the trash: It is a link; neither it nor its target was moved."));
    QCOMPARE(moved.size(), 0);
}

void TestMediaActions::sharesALocalFileAsItIs()
{
    const QString filePath = writtenFile(QStringLiteral("beach walk.jpg"), encodedImage("JPEG"));
    QSignalSpy ready(m_actions.get(), &MediaActions::shareReady);

    m_actions->shareLocalFile(filePath, QStringLiteral("emailplugin"));

    QCOMPARE(ready.size(), 1);
    QCOMPARE(
        ready.first(),
        QVariantList({QStringLiteral("emailplugin"), QUrl::fromLocalFile(filePath), QStringLiteral("image/jpeg")}));
}

void TestMediaActions::doesNotShareAFileThatIsGone()
{
    QSignalSpy ready(m_actions.get(), &MediaActions::shareReady);
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->shareLocalFile(m_folder->filePath(QStringLiteral("gone.jpg")), QStringLiteral("emailplugin"));

    QCOMPARE(failed.size(), 1);
    QCOMPARE(ready.size(), 0);
}

// Under the name it came with; removed with the app
void TestMediaActions::sharesALibraryImageOnceDownloaded()
{
    const QByteArray jpeg = encodedImage("JPEG");
    m_server->answer("GET", fileUrl, fakes::response(200, jpeg));
    m_server->holdAnswers = true;
    server_client::Media image = libraryJpeg;
    image.originalFilename = QStringLiteral("../beach.jpg");  // never outside its folder
    image.storagePath = QStringLiteral("photo/2015/0007.jpg");
    QSignalSpy ready(m_actions.get(), &MediaActions::shareReady);

    m_actions->shareLibraryMedia(image, QStringLiteral("emailplugin"));

    QVERIFY(m_actions->isBusy());
    m_server->releaseAnswers();
    QTRY_COMPARE(ready.size(), 1);
    QVERIFY(!m_actions->isBusy());
    QCOMPARE(ready.first().at(0).toString(), QStringLiteral("emailplugin"));
    QCOMPARE(ready.first().at(2).toString(), QStringLiteral("image/jpeg"));
    const QString filePath = ready.first().at(1).toUrl().toLocalFile();
    QCOMPARE(QFileInfo(filePath).fileName(), QStringLiteral("beach.jpg"));
    QCOMPARE(QDir::cleanPath(filePath), filePath);
    // A Flatpak's /tmp is its own: the program that sends the file could not read it there.
    QVERIFY(filePath.startsWith(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u'/'));
    QFile shared(filePath);
    QVERIFY(shared.open(QIODevice::ReadOnly));
    QCOMPARE(shared.readAll(), jpeg);

    m_actions.reset();

    QVERIFY(!QFileInfo::exists(filePath));
}

// Two items of one name, and one item before and after a rotation: a target may still be reading the first.
void TestMediaActions::keepsSharedFilesApart()
{
    m_server->answer("GET", fileUrl, fakes::response(200, encodedImage("JPEG")));
    m_server->answer(
        "GET", serverUrl + QStringLiteral("/api/v1/media/8/file"), fakes::response(200, encodedImage("PNG")));
    server_client::Media image = libraryJpeg;
    image.storagePath = QStringLiteral("photo/beach.jpg");  // no original name: the stored one
    server_client::Media turned = image;
    turned.revision = 1;
    server_client::Media other = image;
    other.id = 8;
    QSignalSpy ready(m_actions.get(), &MediaActions::shareReady);

    for (const server_client::Media& media : {image, turned, other})
    {
        const qsizetype sharedBefore = ready.size();
        m_actions->shareLibraryMedia(media, QStringLiteral("emailplugin"));
        QTRY_COMPARE(ready.size(), sharedBefore + 1);
    }

    QSet<QString> paths;
    for (const QVariantList& shared : ready)
    {
        const QString filePath = shared.at(1).toUrl().toLocalFile();
        QCOMPARE(QFileInfo(filePath).fileName(), QStringLiteral("beach.jpg"));
        QVERIFY(QFileInfo::exists(filePath));
        paths.insert(filePath);
    }

    QCOMPARE(paths.size(), 3);
}

void TestMediaActions::sharesNothingThatDidNotArrive()
{
    m_server->answer(
        "GET", fileUrl, fakes::response(404, R"({"type":"t","title":"Media not found","status":404,"code":"not_found",
                                              "detail":"It was deleted."})"));
    QSignalSpy ready(m_actions.get(), &MediaActions::shareReady);
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->shareLibraryMedia(libraryJpeg, QStringLiteral("emailplugin"));

    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(ready.size(), 0);
    QVERIFY(!m_actions->isBusy());
}

void TestMediaActions::doesNotShareAVideoFromAnotherServer()
{
    m_actions->shareLibraryMedia(libraryMedia(server_client::MediaKind::Video, QStringLiteral("video/mp4")),
                                 QStringLiteral("emailplugin"));

    QVERIFY(!m_actions->isBusy());
    QCOMPARE(m_server->requestsTo("GET", fileUrl).size(), 0);
}

// The library's own file, a video too: nothing is downloaded or copied.
void TestMediaActions::sharesLibraryMediaFromAServerOnThisComputer()
{
    connectToAServerOnThisComputer(m_folder->path());
    server_client::Media video = libraryMedia(server_client::MediaKind::Video, QStringLiteral("video/mp4"));
    video.storagePath = QStringLiteral("walk.mp4");
    const QString filePath = writtenFile(video.storagePath,
                                         QByteArray("\0\0\0\x18"
                                                    "ftypmp42",
                                                    12));
    QSignalSpy ready(m_actions.get(), &MediaActions::shareReady);

    m_actions->shareLibraryMedia(video, QStringLiteral("emailplugin"));

    QCOMPARE(ready.size(), 1);
    QCOMPARE(ready.first().at(1).toUrl(), QUrl::fromLocalFile(filePath));
    QCOMPARE(m_server->requestsTo("GET", fileUrl).size(), 0);
}

void TestMediaActions::showsAFileInItsFolder()
{
    const QString filePath = writtenFile(QStringLiteral("beach.png"), encodedImage("PNG"));
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->openContainingFolder(filePath);

    QTRY_COMPARE(m_windows->shownFiles, QStringList({filePath}));
    QCOMPARE(failed.size(), 0);
}

// E.g. moved away while it was on screen
void TestMediaActions::reportsAFileThatIsGone()
{
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->openContainingFolder(m_folder->filePath(QStringLiteral("gone.png")));

    QCOMPARE(failed.size(), 1);
    QVERIFY(m_windows->shownFiles.isEmpty());
}

void TestMediaActions::reportsAFileManagerThatDoesNotOpen()
{
    m_windows->opens = false;
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->openContainingFolder(writtenFile(QStringLiteral("beach.png"), encodedImage("PNG")));

    QTRY_COMPARE(failed.size(), 1);
    QVERIFY(failed.first().first().toString().contains(QStringLiteral("No file manager here")));
}

QString TestMediaActions::writtenFile(const QString& name, const QByteArray& content) const
{
    const QString filePath = m_folder->filePath(name);
    QDir().mkpath(QFileInfo(filePath).path());
    QFile file(filePath);
    if (file.open(QIODevice::WriteOnly))
    {
        file.write(content);
    }

    return filePath;
}

// JPEG and TIFF: whatever the orientation was, the image is shown turned as it was on screen, and the pixels
// as stored stay the same. Qt reads the tags here, so this also checks the table of orientations.
void TestMediaActions::savesARotationInTheOrientationTag_data()
{
    QTest::addColumn<QByteArray>("format");
    QTest::addColumn<int>("orientation");
    QTest::addColumn<int>("degrees");

    for (const QByteArray& format : {QByteArray("JPEG"), QByteArray("TIFF")})
    {
        for (int orientation = 1; orientation <= 8; ++orientation)
        {
            for (int degrees : {90, 180, 270})
            {
                QTest::addRow("%s, orientation %d, %d°", format.constData(), orientation, degrees)
                    << format << orientation << degrees;
            }
        }
    }
}

void TestMediaActions::savesARotationInTheOrientationTag()
{
    QFETCH(QByteArray, format);
    QFETCH(int, orientation);
    QFETCH(int, degrees);
    const QString filePath = m_folder->filePath(QStringLiteral("beach.") + QString::fromLatin1(format.toLower()));
    QVERIFY(quarteredImage().save(filePath, format.constData(), 100));
    setOrientationTag(filePath, orientation);
    const QImage shownBefore = shownImage(filePath);
    const QImage storedBefore = storedImage(filePath);
    QSignalSpy saved(m_actions.get(), &MediaActions::rotationSaved);

    m_actions->saveLocalRotation(filePath, degrees);

    QCOMPARE(saved.size(), 1);
    QCOMPARE(shownImage(filePath), turned(shownBefore, degrees));
    QCOMPARE(storedImage(filePath), storedBefore);
}

void TestMediaActions::savesARotationOfAPngInItsPixels()
{
    const QString filePath = m_folder->filePath(QStringLiteral("beach.png"));
    QVERIFY(quarteredImage().save(filePath, "PNG"));
    QSignalSpy saved(m_actions.get(), &MediaActions::rotationSaved);

    m_actions->saveLocalRotation(filePath, 90);

    QCOMPARE(saved.size(), 1);
    QCOMPARE(storedImage(filePath), turned(quarteredImage(), 90));  // lossless
    QCOMPARE(QImageReader(filePath).format(), QByteArray("png"));
}

void TestMediaActions::keepsWhatAPngSaysBesideItsPixels()
{
    const QByteArray resolution("\0\0\0\x64\0\0\0\xc8\0", 9);  // 100 across, 200 down
    QByteArray content = withChunk(encodedImage("PNG"), {"gAMA", QByteArray("\0\0\xb1\x8f", 4)});
    content = withChunk(content, {"eXIf", QByteArray("MM\0*\0\0\0\x08\0\0\0\0\0\0", 14)});
    content = withChunk(content, {"iDOT", QByteArray(28, '\0')});  // where the old pixels were
    content = withChunk(content, {"tEXt", QByteArray("Title\0Beach", 11)}, "IEND");
    QList<PngChunk> chunks = pngChunks(content).value();
    chunks.removeIf([](const PngChunk& chunk) { return chunk.type == "pHYs"; });
    content = withChunk(pngFile(chunks), {"pHYs", resolution});
    const QString filePath = writtenFile(QStringLiteral("beach.png"), content);

    m_actions->saveLocalRotation(filePath, 180);
    QCOMPARE(chunkData(contentOf(filePath), "pHYs"), resolution);

    m_actions->saveLocalRotation(filePath, 90);

    const QByteArray saved = contentOf(filePath);
    QCOMPARE(storedImage(filePath).size(), QSize(3, 4));
    for (const char* type : {"gAMA", "eXIf", "tEXt"})
    {
        QCOMPARE(chunkData(saved, type), chunkData(content, type));
    }

    QCOMPARE(chunkData(saved, "pHYs"), QByteArray("\0\0\0\xc8\0\0\0\x64\0", 9));
    QVERIFY(chunkData(saved, "iDOT").isEmpty());
}

void TestMediaActions::keepsThe16BitsOfAPng()
{
    QImage image(QSize(3, 2), QImage::Format_RGBA64);
    image.fill(QColor::fromRgba64(12345, 23456, 34567, 45678));
    image.setPixelColor(0, 0, QColor::fromRgba64(1, 2, 3, 65535));
    const QString filePath = m_folder->filePath(QStringLiteral("deep.png"));
    QVERIFY(image.save(filePath));

    m_actions->saveLocalRotation(filePath, 90);

    QCOMPARE(QImage(filePath).convertToFormat(QImage::Format_RGBA64), turned(image, 90));
}

void TestMediaActions::keepsTheResolutionOfABmp()
{
    QImage image = quarteredImage();
    image.setDotsPerMeterX(1000);
    image.setDotsPerMeterY(2000);
    const QString filePath = m_folder->filePath(QStringLiteral("beach.bmp"));
    QVERIFY(image.save(filePath));

    m_actions->saveLocalRotation(filePath, 90);

    const QImage saved(filePath);
    QCOMPARE(storedImage(filePath), turned(quarteredImage(), 90));
    QCOMPARE(saved.dotsPerMeterX(), 2000);
    QCOMPARE(saved.dotsPerMeterY(), 1000);
}

// Newer systems tell it by a MIME type of its own, image/apng, older ones do not.
void TestMediaActions::findsAnAnimatedPngByItsContent()
{
    QVERIFY(isKeptByQt(encodedImage("PNG")));
    QVERIFY(!isKeptByQt(withChunk(encodedImage("PNG"), {"acTL", QByteArray(8, '\0')})));
}

// Qt ignores a WebP's orientation tag, and WebP is usually lossy. The file stays as it is.
void TestMediaActions::savesNoRotationThatWouldLoseSomething_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QByteArray>("content");

    const PngChunk animation{"acTL", QByteArray(8, '\0')};
    const PngChunk profile{"iCCP", "grey"};
    QTest::newRow("WebP") << QStringLiteral("beach.webp") << encodedImage("WEBP");
    QTest::newRow("animated PNG") << QStringLiteral("beach.png") << withChunk(encodedImage("PNG"), animation);
    QTest::newRow("grey with alpha and a profile")
        << QStringLiteral("beach.png") << withChunk(smallPng(4, 8, 2), profile);
    QTest::newRow("few greys with a profile") << QStringLiteral("beach.png") << withChunk(smallPng(0, 4, 1), profile);
    QTest::newRow("cut off PNG") << QStringLiteral("beach.png") << encodedImage("PNG").chopped(20);
    QTest::newRow("BMP with transparency") << QStringLiteral("beach.bmp") << bmpWithTransparency();
}

void TestMediaActions::savesNoRotationThatWouldLoseSomething()
{
    QFETCH(QString, name);
    QFETCH(QByteArray, content);
    const QString filePath = writtenFile(name, content);
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->checkLocalRotation(filePath);
    m_actions->saveLocalRotation(filePath, 90);

    QVERIFY(!m_actions->isRotationSavable());
    QCOMPARE(failed.size(), 1);
    QCOMPARE(contentOf(filePath), content);
}

void TestMediaActions::tellsWhichLocalFilesCanBeTurned_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QByteArray>("content");

    QTest::newRow("JPEG") << QStringLiteral("beach.jpg") << encodedImage("JPEG");
    QTest::newRow("PNG") << QStringLiteral("beach.png") << encodedImage("PNG");
    QTest::newRow("PNG with a profile") << QStringLiteral("beach.png")
                                        << withChunk(encodedImage("PNG"), {"iCCP", "colours"});
    QTest::newRow("grey PNG with alpha") << QStringLiteral("beach.png") << smallPng(4, 8, 2);
    QTest::newRow("grey PNG of 16 bits with a profile")
        << QStringLiteral("beach.png") << withChunk(smallPng(0, 16, 1), {"iCCP", "grey"});
    QTest::newRow("BMP") << QStringLiteral("beach.bmp") << encodedImage("BMP");
}

void TestMediaActions::tellsWhichLocalFilesCanBeTurned()
{
    QFETCH(QString, name);
    QFETCH(QByteArray, content);
    const QString filePath = writtenFile(name, content);
    QSignalSpy saved(m_actions.get(), &MediaActions::rotationSaved);

    m_actions->checkLocalRotation(filePath);

    QVERIFY(m_actions->isRotationSavable());
    QCOMPARE(contentOf(filePath), content);  // only looked at
    m_actions->saveLocalRotation(filePath, 90);
    QCOMPARE(saved.size(), 1);

    m_actions->forgetRotationCheck();
    QVERIFY(!m_actions->isRotationSavable());
}

// A JPEG's orientation tag changes nothing else, and a WebP is never turned.
void TestMediaActions::asksTheServerOnlyAboutPixels()
{
    m_server->answer("GET", rotationUrl, fakes::jsonResponse(200, {{QStringLiteral("supported"), true}}));

    m_actions->checkLibraryRotation(libraryJpeg);
    QVERIFY(m_actions->isRotationSavable());

    m_actions->forgetRotationCheck();
    m_actions->checkLibraryRotation(libraryMedia(server_client::MediaKind::Image, QStringLiteral("image/webp")));
    QVERIFY(!m_actions->isRotationSavable());
    QVERIFY(m_server->requestsTo("GET", rotationUrl).isEmpty());

    m_actions->forgetRotationCheck();
    m_actions->checkLibraryRotation(libraryPng);
    QTRY_VERIFY(m_actions->isRotationSavable());
    QCOMPARE(m_server->requestsTo("GET", rotationUrl).size(), 1);
}

void TestMediaActions::offersNoRotationTheServerDoesNotAllow_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QByteArray>("body");

    QTest::newRow("not without loss") << 200 << QByteArray(R"({"supported":false})");
    QTest::newRow("a server too old to tell") << 405 << QByteArray("{}");
}

void TestMediaActions::offersNoRotationTheServerDoesNotAllow()
{
    QFETCH(int, status);
    QFETCH(QByteArray, body);
    m_server->answer("GET", rotationUrl, fakes::response(status, body));
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);

    m_actions->checkLibraryRotation(libraryPng);

    QTRY_COMPARE(m_server->requestsTo("GET", rotationUrl).size(), 1);
    QTest::qWait(50);
    QVERIFY(!m_actions->isRotationSavable());
    QCOMPARE(failed.size(), 0);
}

// The view tells each step of a zoom.
void TestMediaActions::checksEachImageOnce()
{
    m_server->answer("GET", rotationUrl, fakes::jsonResponse(200, {{QStringLiteral("supported"), true}}));

    m_actions->checkLibraryRotation(libraryPng);
    m_actions->checkLibraryRotation(libraryPng);
    QTRY_VERIFY(m_actions->isRotationSavable());
    m_actions->checkLibraryRotation(libraryPng);
    QTest::qWait(50);
    QCOMPARE(m_server->requestsTo("GET", rotationUrl).size(), 1);
}

void TestMediaActions::ignoresAnAnswerAboutAnEarlierImage()
{
    m_server->answer("GET", rotationUrl, fakes::jsonResponse(200, {{QStringLiteral("supported"), true}}));
    m_server->holdAnswers = true;
    m_actions->checkLibraryRotation(libraryPng);
    QTRY_COMPARE(m_server->requestsTo("GET", rotationUrl).size(), 1);

    m_actions->forgetRotationCheck();
    m_server->releaseAnswers();
    QTest::qWait(50);

    QVERIFY(!m_actions->isRotationSavable());
}

void TestMediaActions::savesTheRotationOfALibraryImageOnTheServer()
{
    QJsonObject turned = fakes::imageJson(7);
    turned.insert(QStringLiteral("revision"), 1);
    turned.insert(QStringLiteral("links"), fakes::mediaLinksJson(7, 1));
    m_server->answer("POST", rotationUrl, fakes::jsonResponse(200, turned));
    m_server->holdAnswers = true;
    QSignalSpy librarySaved(m_actions.get(), &MediaActions::libraryRotationSaved);
    QSignalSpy saved(m_actions.get(), &MediaActions::rotationSaved);

    m_actions->saveLibraryRotation(7, 270);

    QVERIFY(m_actions->isBusy());
    QTRY_COMPARE(m_server->requestsTo("POST", rotationUrl).size(), 1);
    m_server->releaseAnswers();
    QTRY_COMPARE(saved.size(), 1);
    QCOMPARE(librarySaved.size(), 1);
    QCOMPARE(librarySaved.first().first().value<server_client::Media>().revision, 1);
    QVERIFY(!m_actions->isBusy());
    const QJsonObject body = QJsonDocument::fromJson(m_server->requestsTo("POST", rotationUrl).first().body).object();
    QCOMPARE(body.value(QStringLiteral("degrees")).toInt(), 270);
}

void TestMediaActions::reportsARotationTheServerRefuses()
{
    m_server->answer("POST",
                     serverUrl + QStringLiteral("/api/v1/media/7/rotation"),
                     fakes::response(422, R"({"type":"t","title":"The image cannot be turned","status":422,
                                              "code":"rotation_not_supported",
                                              "detail":"Its EXIF data cannot be changed."})"));
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);
    QSignalSpy saved(m_actions.get(), &MediaActions::rotationSaved);

    m_actions->saveLibraryRotation(7, 90);

    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().first().toString(),
             QStringLiteral("The rotation could not be saved: The image cannot be turned. "
                            "Its EXIF data cannot be changed."));
    QCOMPARE(saved.size(), 0);
    QVERIFY(!m_actions->isBusy());
}

// The viewer may still show the item.
void TestMediaActions::asksForNothingAfterALogout()
{
    QSignalSpy failed(m_actions.get(), &MediaActions::failed);
    m_connection->logOut();

    m_actions->copyLibraryMedia(libraryJpeg);
    m_actions->saveLibraryRotation(7, 90);

    QCOMPARE(failed.size(), 2);
    QCOMPARE(failed.first().first().toString(),
             QStringLiteral("The image could not be downloaded: Not connected to the server."));
    QCOMPARE(failed.last().first().toString(),
             QStringLiteral("The rotation could not be saved: Not connected to the server."));
    QVERIFY(m_server->requestsTo("GET", fileUrl).isEmpty());
    QVERIFY(m_server->requestsTo("POST", serverUrl + QStringLiteral("/api/v1/media/7/rotation")).isEmpty());
    QVERIFY(!m_actions->isBusy());
}

}  // namespace photobook::media_actions

QTEST_MAIN(photobook::media_actions::TestMediaActions)

#include "TestMediaActions.moc"
