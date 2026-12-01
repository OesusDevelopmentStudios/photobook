/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <optional>

#include <KLocalizedString>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

#include "Downloader.hpp"
#include "LocalMediaFactory.hpp"
#include "e2e/AppSession.hpp"
#include "e2e/EndToEndServer.hpp"
#include "utils/FileHash.hpp"

namespace photobook::e2e
{

namespace
{

using FileState = uploader::Uploader::FileState;

const QDateTime recordedAtUtc(QDate(2025, 7, 14), QTime(16, 3, 5), QTimeZone::UTC);

}  // namespace

// Videos made with FFmpeg, which the test server needs as well to take them
class TestEndToEndVideos : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void uploadsAVideoAndFindsItAsOne();
    void downloadsAVideoAsItWasUploaded();
    void readsTheSameRecordingTimeAsTheServer_data();
    void readsTheSameRecordingTimeAsTheServer();

private:
    // One second long, with FFmpeg's extra arguments, e.g. its metadata; empty if it failed
    QString newVideo(const QString& fileName, const QStringList& metadataArguments = {});
    // Uploaded with a tag of its own, general:<tag>; the video as the server has it then
    std::optional<server_client::Media> upload(const QString& filePath, const QString& tag);

    std::optional<EndToEndServer> m_server;
    std::unique_ptr<AppSession> m_session;
    std::unique_ptr<QTemporaryDir> m_folder;
    QString m_ffmpeg;
};

void TestEndToEndVideos::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
    m_server = EndToEndServer::fromEnvironment();
    if (!m_server.has_value())
    {
        QSKIP("No server: run tests/e2e/run_end_to_end_tests.py");
    }

    m_ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    QVERIFY2(!m_ffmpeg.isEmpty(), "FFmpeg makes the test videos");
}

void TestEndToEndVideos::init()
{
    m_session = std::make_unique<AppSession>();
    QVERIFY2(m_session->logIn(*m_server, userName), qPrintable(m_session->connection().errorMessage()));
    QVERIFY2(m_session->connection().hasVideoSupport(), "The test server has no FFmpeg");
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
}

QString TestEndToEndVideos::newVideo(const QString& fileName, const QStringList& metadataArguments)
{
    // MPEG-4 Part 2: FFmpeg's own encoder and decoder, which every FFmpeg build has
    const QString filePath = m_folder->filePath(fileName);
    QProcess ffmpeg;
    ffmpeg.start(m_ffmpeg,
                 QStringList{QStringLiteral("-loglevel"),
                             QStringLiteral("error"),
                             QStringLiteral("-f"),
                             QStringLiteral("lavfi"),
                             QStringLiteral("-i"),
                             QStringLiteral("testsrc=size=64x48:rate=10:duration=1"),
                             QStringLiteral("-c:v"),
                             QStringLiteral("mpeg4")} +
                     metadataArguments + QStringList{filePath});
    const bool made =
        ffmpeg.waitForFinished(30000) && ffmpeg.exitStatus() == QProcess::NormalExit && ffmpeg.exitCode() == 0;
    if (!made)
    {
        qWarning("FFmpeg: %s", ffmpeg.readAllStandardError().constData());
    }

    return made ? filePath : QString();
}

std::optional<server_client::Media> TestEndToEndVideos::upload(const QString& filePath, const QString& tag)
{
    const auto [state, message] = m_session->upload(filePath, {{QStringLiteral("general"), tag}});
    if (state != FileState::Uploaded)
    {
        qWarning("Upload: %s", qPrintable(message));
        return std::nullopt;
    }

    const QList<server_client::Media> found = m_session->search(QStringLiteral("general:") + tag);
    return found.size() == 1 ? std::optional(found.first()) : std::nullopt;
}

void TestEndToEndVideos::uploadsAVideoAndFindsItAsOne()
{
    const QString video = newVideo(QStringLiteral("waves.mp4"));
    QVERIFY(!video.isEmpty());

    const std::optional<server_client::Media> uploaded = upload(video, QStringLiteral("waves_video"));

    QVERIFY(uploaded.has_value());
    QCOMPARE(uploaded->mediaKind, server_client::MediaKind::Video);
    QCOMPARE(uploaded->durationMs, Q_INT64_C(1000));
    const QList<server_client::Media> videos = m_session->search(QStringLiteral("general:waves_video meta:video"));
    QCOMPARE(videos.size(), 1);
    QCOMPARE(videos.first().id, uploaded->id);
}

// Over real HTTP, through the part file, under the name it was uploaded with
void TestEndToEndVideos::downloadsAVideoAsItWasUploaded()
{
    // A title of its own, or FFmpeg makes the same file as another test's, which the server has already
    const QString video =
        newVideo(QStringLiteral("breakers.mp4"), {QStringLiteral("-metadata"), QStringLiteral("title=breakers")});
    QVERIFY(!video.isEmpty());
    const std::optional<server_client::Media> uploaded = upload(video, QStringLiteral("breakers_video"));
    QVERIFY(uploaded.has_value());
    const QTemporaryDir target;
    downloader::Downloader downloader(&m_session->connection(), m_session->settings());
    QSignalSpy finished(&downloader, &downloader::Downloader::finished);

    downloader.download({*uploaded}, QUrl::fromLocalFile(target.path()));

    QVERIFY(finished.wait(30000));
    QCOMPARE(finished.first().at(1).toStringList(), QStringList());
    const QString downloaded = target.filePath(QStringLiteral("breakers.mp4"));
    QCOMPARE(finished.first().at(0).toStringList(), QStringList{downloaded});
    QCOMPARE(utils::sha256Of(downloaded), utils::sha256Of(video));
    QCOMPARE(utils::sha256Of(downloaded), uploaded->sha256);
}

// The app's own reader and the server's FFmpeg: the same date for a local video and for it in the library
void TestEndToEndVideos::readsTheSameRecordingTimeAsTheServer_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QStringList>("metadata");
    QTest::addColumn<QString>("tag");
    QTest::addColumn<QDateTime>("expected");  // the local wall-clock time, as the server gives it

    QTest::newRow("UTC") << QStringLiteral("tide.mp4")
                         << QStringList{QStringLiteral("-metadata"),
                                        QStringLiteral("creation_time=") + recordedAtUtc.toString(Qt::ISODate)}
                         << QStringLiteral("tide_video") << QDateTime(recordedAtUtc.date(), recordedAtUtc.time());
    // Apple's key, which FFmpeg writes with use_metadata_tags: the time where it was recorded
    QTest::newRow("Apple's local time")
        << QStringLiteral("harbour.mov")
        << QStringList{QStringLiteral("-movflags"),
                       QStringLiteral("use_metadata_tags"),
                       QStringLiteral("-metadata"),
                       QStringLiteral("com.apple.quicktime.creationdate=2025-07-14T18:03:05+0200"),
                       QStringLiteral("-metadata"),
                       QStringLiteral("creation_time=") + recordedAtUtc.toString(Qt::ISODate)}
        << QStringLiteral("harbour_video") << QDateTime(QDate(2025, 7, 14), QTime(18, 3, 5));
}

void TestEndToEndVideos::readsTheSameRecordingTimeAsTheServer()
{
    QFETCH(QString, fileName);
    QFETCH(QStringList, metadata);
    QFETCH(QString, tag);
    QFETCH(QDateTime, expected);
    const QString video = newVideo(fileName, metadata);
    QVERIFY(!video.isEmpty());

    const std::optional<server_client::Media> uploaded = upload(video, tag);
    const QDateTime local = local_media::createMediaLoader()->readCaptureDate(video);

    QVERIFY(uploaded.has_value());
    QCOMPARE(uploaded->takenAtSource, server_client::TakenAtSource::Container);
    QCOMPARE(uploaded->takenAt, expected);
    // A UTC time is shown in this computer's time zone; the server's is its wall-clock time in UTC.
    const QDateTime localWallClock = local.timeSpec() == Qt::UTC ? QDateTime(local.date(), local.time()) : local;
    QCOMPARE(localWallClock, expected);
}

}  // namespace photobook::e2e

QTEST_GUILESS_MAIN(photobook::e2e::TestEndToEndVideos)
#include "TestEndToEndVideos.moc"
