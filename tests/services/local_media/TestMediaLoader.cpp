/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QMimeDatabase>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>
#include <QtEndian>

#include <exiv2/exiv2.hpp>

#include "LocalMediaFactory.hpp"
#include "MediaLoader.hpp"

namespace
{

// Builds a minimal EXIF block (a JPEG "APP1" segment) that contains only the orientation tag.
// Qt's JPEG writer cannot store an orientation, so the tests add it themselves.
// Orientation values (EXIF tag 0x0112): 1 = normal, 3 = rotate 180°, 6 = rotate 90° clockwise,
// 8 = rotate 270° clockwise.
QByteArray exifSegmentWithOrientation(quint8 orientation)
{
    QByteArray segment;
    segment += QByteArray::fromHex("FFE1");              // APP1 marker
    segment += QByteArray::fromHex("0022");              // segment length: 34 bytes, marker not counted
    segment += QByteArray::fromHex("457869660000");      // "Exif" followed by two zero bytes
    segment += QByteArray::fromHex("4D4D002A00000008");  // TIFF header: big-endian, 42, directory at offset 8
    segment += QByteArray::fromHex("0001");              // the directory has one entry:
    segment += QByteArray::fromHex("0112000300000001");  //   tag 0112 (Orientation), type 0003 (SHORT), 1 value
    segment += QByteArray::fromHex("00");                //   value, high byte
    segment += static_cast<char>(orientation);           //   value, low byte
    segment += QByteArray::fromHex("0000");              //   padding to 4 bytes
    segment += QByteArray::fromHex("00000000");          // no further directory
    return segment;
}

// A 1 x 1 GIF with the given number of frames. Built by hand because Qt cannot write GIF files.
QByteArray gifWithFrames(int frameCount)
{
    QByteArray gif;
    gif += QByteArray::fromHex("474946383961");  // "GIF89a"
    gif += QByteArray::fromHex("01000100");      // width 1, height 1
    gif += QByteArray::fromHex("800000");        // global color table with 2 colors follows
    gif += QByteArray::fromHex("000000FFFFFF");  // the colors: black, white
    for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex)
    {
        gif += QByteArray::fromHex("21F904000A0000");      // graphic control extension: show for 0.1 s
        gif += QByteArray::fromHex("00");                  //   end of extension
        gif += QByteArray::fromHex("2C0000000001000100");  // image descriptor: 1 x 1 at position 0, 0
        gif += QByteArray::fromHex("00");                  //   no local color table
        gif += QByteArray::fromHex("0202440100");          // LZW data: one black pixel
    }

    gif += QByteArray::fromHex("3B");  // end of file
    return gif;
}

// The first bytes of a video file in each container the app plays: enough for the MIME database to tell the type
// from the content. No video data follows; the loader does not read any.
QByteArray isoMediaStart(const char* brand)
{
    return QByteArray::fromHex("00000018") + "ftyp" + brand + QByteArray::fromHex("00000200") + brand + "iso2";
}

QByteArray ebmlStart(const char* docType)
{
    const QByteArray type(docType);
    return QByteArray::fromHex("1A45DFA3") + static_cast<char>(0x80 + 3 + type.size()) + QByteArray::fromHex("4282") +
           static_cast<char>(0x80 + type.size()) + type;
}

QByteArray aviStart()
{
    return QByteArrayLiteral("RIFF") + QByteArray::fromHex("24000000") + "AVI LIST";
}

template <typename Number> QByteArray bigEndian(Number number)
{
    QByteArray bytes(sizeof(Number), '\0');
    qToBigEndian(number, bytes.data());
    return bytes;
}

// An MP4 or QuickTime box: its size, its type, its content
QByteArray box(const QByteArray& type, const QByteArray& content)
{
    return bigEndian<quint32>(8 + content.size()) + type + content;
}

constexpr qint64 secondsFrom1904To1970 = 2082844800;
const QDateTime recordedAtUtc(QDate(2025, 7, 14), QTime(16, 3, 5), QTimeZone::UTC);

// The movie header with its creation time as stored: seconds since 1904, 32 bits; version 1 has 64.
QByteArray movieHeader(quint32 creationTime)
{
    return box("mvhd", QByteArray::fromHex("00000000") + bigEndian(creationTime) + QByteArray(88, '\0'));
}

QByteArray movieHeaderVersion1(qint64 creationTime)
{
    return box("mvhd", QByteArray::fromHex("01000000") + bigEndian(creationTime) + QByteArray(100, '\0'));
}

quint32 since1904(const QDateTime& time)
{
    return static_cast<quint32>(time.toSecsSinceEpoch() + secondsFrom1904To1970);
}

// Apple's metadata as an iPhone writes it: key names, then each value in a box named after its key's number
QByteArray appleMetadata(const QByteArray& creationDate, bool isoFullBox = false)
{
    const auto key = [](const QByteArray& name) { return bigEndian<quint32>(8 + name.size()) + "mdta" + name; };
    const QByteArray keys = box("keys",
                                QByteArray::fromHex("00000000") + bigEndian<quint32>(2) +
                                    key("com.apple.quicktime.make") + key("com.apple.quicktime.creationdate"));
    const QByteArray text = QByteArray::fromHex("0000000100000000");  // UTF-8, no locale
    const QByteArray items = box("ilst",
                                 box(bigEndian<quint32>(1), box("data", text + "Camera")) +
                                     box(bigEndian<quint32>(2), box("data", text + creationDate)));
    const QByteArray handler = box("hdlr", QByteArray::fromHex("0000000000000000") + "mdta" + QByteArray(12, '\0'));
    return box("meta", (isoFullBox ? QByteArray::fromHex("00000000") : QByteArray()) + handler + keys + items);
}

// The movie box after the frames, as cameras often write it
QByteArray isoMediaFile(const QByteArray& movieContent)
{
    return isoMediaStart("isom") + box("mdat", QByteArray(64, 'x')) + box("moov", movieContent);
}

// A Matroska file with the segment's date, as nanoseconds since 2001; the segment's size unknown, as when recording
QByteArray matroskaFile(std::optional<qint64> nanosecondsSince2001)
{
    const QByteArray seekHead = QByteArray::fromHex("114D9B74") + "\x84" + QByteArray(4, '\0');
    const QByteArray timestampScale = QByteArray::fromHex("2AD7B1") + "\x83" + QByteArray::fromHex("0F4240");
    const QByteArray date = nanosecondsSince2001.has_value()
                                ? QByteArray::fromHex("4461") + "\x88" + bigEndian(*nanosecondsSince2001)
                                : QByteArray();
    const QByteArray infoContent = timestampScale + date;
    const QByteArray info =
        QByteArray::fromHex("1549A966") + static_cast<char>(0x80 + infoContent.size()) + infoContent;
    const QByteArray cluster = QByteArray::fromHex("1F43B675") + "\x84" + QByteArray(4, '\0');
    return ebmlStart("matroska") + QByteArray::fromHex("1853806701FFFFFFFFFFFFFF") + seekHead + info + cluster;
}

qint64 nanosecondsSince2001(const QDateTime& time)
{
    return QDateTime(QDate(2001, 1, 1), QTime(0, 0), QTimeZone::UTC).msecsTo(time) * 1000000;
}

}  // namespace

namespace photobook::local_media
{

// All test images are generated here, in a temporary folder, so the tests need no image files in git.
class TestMediaLoader : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();

    void readsSizeAndTypeOfPng();
    void returnsAbsolutePath();
    void detectsTypeFromContent_data();
    void detectsTypeFromContent();
    void appliesExifOrientation_data();
    void appliesExifOrientation();
    void detectsAnimation_data();
    void detectsAnimation();
    void readsCaptureDate_data();
    void readsCaptureDate();
    void readsTheCameraAndTheSoftware_data();
    void readsTheCameraAndTheSoftware();
    void readsLatin1Text();
    void ignoresACameraThatIsNoText();
    void readsTheSoftwareFromAPngsText();
    void ignoresTheTextOfOtherFormats();
    void tellsVideosFromTheirContent_data();
    void tellsVideosFromTheirContent();
    void readsTheRecordingTimeOfAVideo_data();
    void readsTheRecordingTimeOfAVideo();
    void givesAVideoItsRecordingTime();

    void reportsWhyItCannotLoad_data();
    void reportsWhyItCannotLoad();
    void reportsUnreadableFile();

    void describesEveryError();

private:
    QString pathInTemporaryFolder(const QString& fileName) const;
    QString writeTestImage(const QString& fileName, const char* format, QSize storedSize);
    QString writeJpegWithExifOrientation(const QString& fileName, QSize storedSize, quint8 exifOrientation);
    QString writeFile(const QString& fileName, const QByteArray& content);
    void writeExifTags(const QString& imagePath, const QList<std::pair<QString, QString>>& tags);

    QTemporaryDir m_temporaryFolder;
    std::unique_ptr<MediaLoader> m_mediaLoader;
};

void TestMediaLoader::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");

    QVERIFY(m_temporaryFolder.isValid());
    m_mediaLoader = createMediaLoader();
}

void TestMediaLoader::readsSizeAndTypeOfPng()
{
    const QString imagePath = writeTestImage(QStringLiteral("landscape.png"), "PNG", QSize(40, 20));

    const auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->displaySize, QSize(40, 20));
    QCOMPARE(result->mimeType, QStringLiteral("image/png"));
    QVERIFY(!result->animated);
    QVERIFY(!result->captureDate.isValid());
    QVERIFY(!result->video);
}

void TestMediaLoader::returnsAbsolutePath()
{
    const QString absolutePath = writeTestImage(QStringLiteral("relative.png"), "PNG", QSize(10, 10));
    const QString relativePath = QDir::current().relativeFilePath(absolutePath);

    const auto result = m_mediaLoader->loadInfo(relativePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->filePath, absolutePath);
}

void TestMediaLoader::detectsTypeFromContent_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QByteArray>("format");
    QTest::addColumn<QSize>("size");
    QTest::addColumn<QString>("expectedMimeType");

    QTest::newRow("detectsTypeFromContentWhenExtensionIsWrong")
        << QStringLiteral("really_a_png.jpg") << QByteArrayLiteral("PNG") << QSize(30, 10)
        << QStringLiteral("image/png");
    QTest::newRow("detectsTypeFromContentWhenExtensionIsMissing")
        << QStringLiteral("no_extension") << QByteArrayLiteral("JPEG") << QSize(16, 8) << QStringLiteral("image/jpeg");
}

void TestMediaLoader::detectsTypeFromContent()
{
    QFETCH(QString, fileName);
    QFETCH(QByteArray, format);
    QFETCH(QSize, size);
    QFETCH(QString, expectedMimeType);
    const QString imagePath = writeTestImage(fileName, format.constData(), size);

    const auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->mimeType, expectedMimeType);
    QCOMPARE(result->displaySize, size);
}

void TestMediaLoader::appliesExifOrientation_data()
{
    QTest::addColumn<int>("exifOrientation");
    QTest::addColumn<QSize>("expectedDisplaySize");

    // Every test image is stored as 40 x 20 (landscape).
    QTest::newRow("normal") << 1 << QSize(40, 20);
    QTest::newRow("rotate 180") << 3 << QSize(40, 20);
    QTest::newRow("rotate 90 (camera held upright)") << 6 << QSize(20, 40);
    QTest::newRow("rotate 270") << 8 << QSize(20, 40);
}

void TestMediaLoader::appliesExifOrientation()
{
    QFETCH(int, exifOrientation);
    QFETCH(QSize, expectedDisplaySize);

    const QString imagePath = writeJpegWithExifOrientation(
        QStringLiteral("orientation_%1.jpg").arg(exifOrientation), QSize(40, 20), quint8(exifOrientation));

    const auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->displaySize, expectedDisplaySize);
}

void TestMediaLoader::detectsAnimation_data()
{
    QTest::addColumn<int>("frameCount");
    QTest::addColumn<bool>("expectedAnimated");

    QTest::newRow("single frame") << 1 << false;
    QTest::newRow("two frames") << 2 << true;
}

void TestMediaLoader::detectsAnimation()
{
    QFETCH(int, frameCount);
    QFETCH(bool, expectedAnimated);
    const QString imagePath = writeFile(QStringLiteral("frames.gif"), gifWithFrames(frameCount));

    const auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->mimeType, QStringLiteral("image/gif"));
    QCOMPARE(result->displaySize, QSize(1, 1));
    QCOMPARE(result->animated, expectedAnimated);
}

void TestMediaLoader::readsCaptureDate_data()
{
    // EXIF values; an empty string leaves the tag out
    QTest::addColumn<QString>("originalDate");
    QTest::addColumn<QString>("digitizedDate");
    QTest::addColumn<QString>("editDate");
    QTest::addColumn<QDateTime>("expectedCaptureDate");

    const QDateTime summerEvening(QDate(2024, 7, 14), QTime(18, 30, 5));
    const QDateTime winterMorning(QDate(2023, 1, 2), QTime(8, 0, 0));

    QTest::newRow("original") << QStringLiteral("2024:07:14 18:30:05") << QString() << QString() << summerEvening;
    QTest::newRow("digitized only") << QString() << QStringLiteral("2024:07:14 18:30:05") << QString() << summerEvening;
    QTest::newRow("original wins") << QStringLiteral("2024:07:14 18:30:05") << QStringLiteral("2023:01:02 08:00:00")
                                   << QString() << summerEvening;
    QTest::newRow("unset camera clock") << QStringLiteral("0000:00:00 00:00:00") << QString() << QString()
                                        << QDateTime();
    QTest::newRow("only an edit date") << QString() << QString() << QStringLiteral("2023:01:02 08:00:00")
                                       << QDateTime();
    QTest::newRow("unset original, digitized set")
        << QStringLiteral("0000:00:00 00:00:00") << QStringLiteral("2023:01:02 08:00:00") << QString() << winterMorning;
}

void TestMediaLoader::readsCaptureDate()
{
    QFETCH(QString, originalDate);
    QFETCH(QString, digitizedDate);
    QFETCH(QString, editDate);
    QFETCH(QDateTime, expectedCaptureDate);
    const QString imagePath = writeTestImage(QStringLiteral("dated.jpg"), "JPEG", QSize(10, 10));
    writeExifTags(imagePath,
                  {
                      {QStringLiteral("Exif.Photo.DateTimeOriginal"), originalDate},
                      {QStringLiteral("Exif.Photo.DateTimeDigitized"), digitizedDate},
                      {QStringLiteral("Exif.Image.DateTime"), editDate},
                  });

    const auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->captureDate, expectedCaptureDate);
    QCOMPARE(m_mediaLoader->readCaptureDate(imagePath), expectedCaptureDate);
}

void TestMediaLoader::readsTheCameraAndTheSoftware_data()
{
    QTest::addColumn<QString>("written");
    QTest::addColumn<QString>("read");

    QTest::newRow("as written") << "Sample Model 6" << "Sample Model 6";
    QTest::newRow("filled up with spaces") << "Sample   " << "Sample";
    QTest::newRow("filled up with NULs") << QStringLiteral("Sample") + QChar::Null + QStringLiteral("rest") << "Sample";
    QTest::newRow("several lines") << "Sample\r\nEditor\t2" << "Sample Editor 2";
    QTest::newRow("a control character") << "Sample\aEditor" << "Sample Editor";
    QTest::newRow("beyond ASCII") << QStringLiteral("Caf\u00e9 \U0001F3A8") << QStringLiteral("Caf\u00e9 \U0001F3A8");
    QTest::newRow("endless, of wide characters")
        << QStringLiteral("\U0001F3A8").repeated(300) << QStringLiteral("\U0001F3A8").repeated(200);
    QTest::newRow("only spaces") << "    " << "";
    QTest::newRow("endless") << QString(500, u'x') << QString(200, u'x');
    QTest::newRow("nothing") << "" << "";
}

// Tidied as the library server does it, so a photo names the same on this computer as in the library
void TestMediaLoader::readsTheCameraAndTheSoftware()
{
    QFETCH(const QString, written);
    const QString imagePath = writeTestImage(QStringLiteral("camera.jpg"), "JPEG", QSize(10, 10));
    writeExifTags(imagePath,
                  {
                      {QStringLiteral("Exif.Image.Make"), QStringLiteral("Sample Maker")},
                      {QStringLiteral("Exif.Image.Model"), written},
                      {QStringLiteral("Exif.Image.Software"), QStringLiteral("Sample Editor")},
                  });

    const auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->cameraMake, QStringLiteral("Sample Maker"));
    QTEST(result->cameraModel, "read");
    QCOMPARE(result->software, QStringLiteral("Sample Editor"));
}

// EXIF names no encoding; UTF-8 is among the cases above.
void TestMediaLoader::readsLatin1Text()
{
    const QString imagePath = writeTestImage(QStringLiteral("camera.jpg"), "JPEG", QSize(10, 10));
    const auto image = Exiv2::ImageFactory::open(imagePath.toStdString());
    image->exifData()["Exif.Image.Make"] = std::string("Caf\xe9 2");
    image->exifData()["Exif.Image.Model"] = std::string("Caf\xe9");  // as if the last character were cut off
    image->writeMetadata();

    const auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->cameraMake, QStringLiteral("Caf\u00e9 2"));
    QCOMPARE(result->cameraModel, QStringLiteral("Caf\u00e9"));
}

void TestMediaLoader::ignoresACameraThatIsNoText()
{
    const QString imagePath = writeTestImage(QStringLiteral("camera.jpg"), "JPEG", QSize(10, 10));
    const auto image = Exiv2::ImageFactory::open(imagePath.toStdString());
    const Exiv2::DataValue bytes(reinterpret_cast<const Exiv2::byte*>("Sample"), 6);
    image->exifData().add(Exiv2::ExifKey("Exif.Image.Model"), &bytes);
    image->writeMetadata();

    const auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->cameraModel, QString());
}

// Drawing programs write it there; EXIF comes first.
void TestMediaLoader::readsTheSoftwareFromAPngsText()
{
    QImage drawing(QSize(10, 10), QImage::Format_RGB32);
    drawing.fill(Qt::darkCyan);
    drawing.setText(QStringLiteral("Software"), QStringLiteral("Sample\aStudio"));
    const QString imagePath = pathInTemporaryFolder(QStringLiteral("drawing.png"));
    QVERIFY(drawing.save(imagePath));

    auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->software, QStringLiteral("Sample Studio"));
    QCOMPARE(result->cameraModel, QString());

    writeExifTags(imagePath, {{QStringLiteral("Exif.Image.Software"), QStringLiteral("Sample Editor")}});
    result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->software, QStringLiteral("Sample Editor"));
}

// As in the library: Qt reads a JPEG's comment "Software: ..." as such a text.
void TestMediaLoader::ignoresTheTextOfOtherFormats()
{
    QImage photo(QSize(10, 10), QImage::Format_RGB32);
    photo.fill(Qt::darkCyan);
    photo.setText(QStringLiteral("Software"), QStringLiteral("Sample Studio"));
    const QString imagePath = pathInTemporaryFolder(QStringLiteral("photo.jpg"));
    QVERIFY(photo.save(imagePath));
    QCOMPARE(QImageReader(imagePath).text(QStringLiteral("Software")), QStringLiteral("Sample Studio"));

    const auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(result.has_value());
    QCOMPARE(result->software, QString());
}

void TestMediaLoader::tellsVideosFromTheirContent_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QByteArray>("content");
    QTest::addColumn<QString>("mimeType");  // as the MIME database names it
    QTest::newRow("mp4") << QStringLiteral("clip.bin") << isoMediaStart("isom") << QStringLiteral("video/mp4");
    QTest::newRow("m4v") << QStringLiteral("clip.bin") << isoMediaStart("M4V ") << QStringLiteral("video/mp4");
    QTest::newRow("quicktime") << QStringLiteral("clip.bin") << isoMediaStart("qt  ")
                               << QStringLiteral("video/quicktime");
    QTest::newRow("webm") << QStringLiteral("clip.bin") << ebmlStart("webm") << QStringLiteral("video/webm");
    // A Matroska file may hold only sound: its name says it is a video.
    QTest::newRow("matroska") << QStringLiteral("clip.mkv") << ebmlStart("matroska")
                              << QStringLiteral("video/x-matroska");
    QTest::newRow("avi") << QStringLiteral("clip.bin") << aviStart() << QStringLiteral("video/x-msvideo");
}

// Most names say nothing here: the content decides, as for images.
void TestMediaLoader::tellsVideosFromTheirContent()
{
    QFETCH(QString, fileName);
    QFETCH(QByteArray, content);
    QFETCH(QString, mimeType);
    const QString videoPath = writeFile(fileName, content);

    const auto result = m_mediaLoader->loadInfo(videoPath);

    QVERIFY(result.has_value());
    QVERIFY(result->video);
    QCOMPARE(result->filePath, videoPath);
    QCOMPARE(result->mimeType, QMimeDatabase().mimeTypeForName(mimeType).name());
    QVERIFY(!result->displaySize.isValid());
}

void TestMediaLoader::readsTheRecordingTimeOfAVideo_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QByteArray>("content");
    QTest::addColumn<QDateTime>("expected");  // invalid: none

    const QDateTime localTime(QDate(2025, 7, 14), QTime(18, 3, 5));  // where it was recorded, as EXIF dates are
    const QByteArray header = movieHeader(since1904(recordedAtUtc));
    QTest::newRow("movie header") << QStringLiteral("clip.mp4") << isoMediaFile(header) << recordedAtUtc;
    QTest::newRow("movie header, version 1")
        << QStringLiteral("clip.mp4") << isoMediaFile(movieHeaderVersion1(since1904(recordedAtUtc))) << recordedAtUtc;
    QTest::newRow("movie header counting from 1970")
        << QStringLiteral("clip.mp4")
        << isoMediaFile(movieHeader(static_cast<quint32>(recordedAtUtc.toSecsSinceEpoch()))) << recordedAtUtc;
    QTest::newRow("movie header without a date")
        << QStringLiteral("clip.mp4") << isoMediaFile(movieHeader(0)) << QDateTime();
    QTest::newRow("movie header before 1971")
        << QStringLiteral("clip.mp4")
        << isoMediaFile(movieHeader(since1904(QDateTime(QDate(1970, 6, 1), QTime(0, 0), QTimeZone::UTC))))
        << QDateTime();
    QTest::newRow("Apple's local time first")
        << QStringLiteral("clip.mov") << isoMediaFile(header + appleMetadata("2025-07-14T18:03:05+0200")) << localTime;
    QTest::newRow("Apple's local time in an ISO meta box")
        << QStringLiteral("clip.mov") << isoMediaFile(header + appleMetadata("2025-07-14T18:03:05+02:00", true))
        << localTime;
    QTest::newRow("Apple's local time in the user data box, as FFmpeg writes it")
        << QStringLiteral("clip.mov") << isoMediaFile(header + box("udta", appleMetadata("2025-07-14T18:03:05+0200")))
        << localTime;
    QTest::newRow("Apple's time listed twice")
        << QStringLiteral("clip.mov")
        << isoMediaFile(header + appleMetadata("2025-07-14T18:03:05+0200;2025-07-14T18:03:05+0200")) << localTime;
    QTest::newRow("Apple's time without its offset")
        << QStringLiteral("clip.mov") << isoMediaFile(header + appleMetadata("2025-07-14T18:03:05")) << recordedAtUtc;
    // The frames' box larger than 32 bits can say: its size follows the type
    QTest::newRow("64-bit box size") << QStringLiteral("clip.mp4")
                                     << isoMediaStart("isom") + bigEndian<quint32>(1) + "mdat" +
                                            bigEndian<quint64>(16 + 8) + QByteArray(8, 'x') + box("moov", header)
                                     << recordedAtUtc;
    QTest::newRow("no movie box") << QStringLiteral("clip.mp4")
                                  << isoMediaStart("isom") + box("mdat", QByteArray(8, 'x')) << QDateTime();
    QTest::newRow("segment date") << QStringLiteral("clip.mkv") << matroskaFile(nanosecondsSince2001(recordedAtUtc))
                                  << recordedAtUtc;
    QTest::newRow("no segment date") << QStringLiteral("clip.mkv") << matroskaFile(std::nullopt) << QDateTime();
    QTest::newRow("AVI") << QStringLiteral("clip.avi") << aviStart() << QDateTime();
    QTest::newRow("damaged") << QStringLiteral("clip.mp4") << isoMediaStart("isom") + bigEndian<quint32>(4000) + "moov"
                             << QDateTime();
}

// As the library server reads it, so a video has the same date on this computer as in the library
void TestMediaLoader::readsTheRecordingTimeOfAVideo()
{
    QFETCH(QString, fileName);
    QFETCH(QByteArray, content);
    QFETCH(QDateTime, expected);
    const QString videoPath = writeFile(fileName, content);

    const QDateTime recordingTime = m_mediaLoader->readCaptureDate(videoPath);

    QCOMPARE(recordingTime, expected);
    if (expected.isValid())
    {
        QCOMPARE(recordingTime.timeRepresentation(), expected.timeRepresentation());  // local time stays local
    }
}

void TestMediaLoader::givesAVideoItsRecordingTime()
{
    const QString videoPath =
        writeFile(QStringLiteral("clip.mp4"), isoMediaFile(movieHeader(since1904(recordedAtUtc))));

    const auto result = m_mediaLoader->loadInfo(videoPath);

    QVERIFY(result.has_value());
    QVERIFY(result->video);
    QCOMPARE(result->captureDate, recordedAtUtc);
}

// The paths are made here, as each row needs its file, its folder or nothing at all.
void TestMediaLoader::reportsWhyItCannotLoad_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<MediaLoadError>("expectedError");

    const QByteArray text = QByteArrayLiteral("Just some text.");
    QTest::newRow("reportsMissingFile") << pathInTemporaryFolder(QStringLiteral("does_not_exist.png"))
                                        << MediaLoadError::FileNotFound;
    QTest::newRow("reportsFolderAsNotAFile") << m_temporaryFolder.path() << MediaLoadError::NotAFile;
    QTest::newRow("reportsNonImageAsUnsupported")
        << writeFile(QStringLiteral("notes.png"), text) << MediaLoadError::UnsupportedFormat;
    // A valid PNG signature followed by garbage: the format is recognised, but the data cannot be read.
    const QByteArray pngSignature = QByteArray::fromHex("89504E470D0A1A0A");
    QTest::newRow("reportsDamagedImageAsInvalid")
        << writeFile(QStringLiteral("damaged.png"), pngSignature + QByteArray(64, 'x'))
        << MediaLoadError::InvalidImageData;
    QTest::newRow("doesNotTakeAFileForAVideoByItsName")
        << writeFile(QStringLiteral("notes.mp4"), text) << MediaLoadError::UnsupportedFormat;
    QTest::newRow("doesNotTakeMatroskaSoundForAVideo")
        << writeFile(QStringLiteral("song.mka"), ebmlStart("matroska")) << MediaLoadError::UnsupportedFormat;
}

void TestMediaLoader::reportsWhyItCannotLoad()
{
    QFETCH(QString, path);
    QFETCH(MediaLoadError, expectedError);

    const auto result = m_mediaLoader->loadInfo(path);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), expectedError);
}

void TestMediaLoader::reportsUnreadableFile()
{
    const QString imagePath = writeTestImage(QStringLiteral("unreadable.png"), "PNG", QSize(10, 10));
    QFile::setPermissions(imagePath, QFileDevice::WriteOwner);
    if (QFileInfo(imagePath).isReadable())
    {
        QSKIP("File permissions are not enforced here (e.g. running as root).");
    }

    const auto result = m_mediaLoader->loadInfo(imagePath);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), MediaLoadError::PermissionDenied);
}

void TestMediaLoader::describesEveryError()
{
    const MediaLoadError allErrors[] = {
        MediaLoadError::FileNotFound,
        MediaLoadError::NotAFile,
        MediaLoadError::PermissionDenied,
        MediaLoadError::UnsupportedFormat,
        MediaLoadError::InvalidImageData,
    };

    for (const MediaLoadError error : allErrors)
    {
        QVERIFY2(!describeError(error).isEmpty(), "every error needs a message the user can read");
    }
}

QString TestMediaLoader::pathInTemporaryFolder(const QString& fileName) const
{
    return m_temporaryFolder.filePath(fileName);
}

QString TestMediaLoader::writeTestImage(const QString& fileName, const char* format, QSize storedSize)
{
    QImage image(storedSize, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);

    const QString imagePath = pathInTemporaryFolder(fileName);
    QImageWriter writer(imagePath, format);
    if (!writer.write(image))
    {
        qFatal("Could not write test image %s: %s", qPrintable(imagePath), qPrintable(writer.errorString()));
    }

    return imagePath;
}

QString TestMediaLoader::writeJpegWithExifOrientation(const QString& fileName, QSize storedSize, quint8 exifOrientation)
{
    QImage image(storedSize, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);

    QByteArray jpegData;
    QBuffer jpegBuffer(&jpegData);
    jpegBuffer.open(QIODevice::WriteOnly);
    if (!image.save(&jpegBuffer, "JPEG"))
    {
        qFatal("Could not encode test JPEG");
    }

    // A JPEG file starts with the 2-byte "start of image" marker; the EXIF segment goes right after it.
    const int startOfImageMarkerLength = 2;
    jpegData.insert(startOfImageMarkerLength, exifSegmentWithOrientation(exifOrientation));

    return writeFile(fileName, jpegData);
}

// Uses exiv2 to add the tags; tags with an empty value are left out.
void TestMediaLoader::writeExifTags(const QString& imagePath, const QList<std::pair<QString, QString>>& tags)
{
    const auto image = Exiv2::ImageFactory::open(QFile::encodeName(imagePath).toStdString());
    image->readMetadata();
    Exiv2::ExifData& exifData = image->exifData();
    for (const auto& [key, value] : tags)
    {
        if (!value.isEmpty())
        {
            exifData[key.toStdString()] = value.toStdString();
        }
    }

    image->writeMetadata();
}

QString TestMediaLoader::writeFile(const QString& fileName, const QByteArray& content)
{
    const QString filePath = pathInTemporaryFolder(fileName);
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size())
    {
        qFatal("Could not write test file %s", qPrintable(filePath));
    }

    return filePath;
}

}  // namespace photobook::local_media

QTEST_GUILESS_MAIN(photobook::local_media::TestMediaLoader)

#include "TestMediaLoader.moc"
