/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include "Connection.hpp"
#include "Downloader.hpp"
#include "Settings.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/KeptLogin.hpp"

namespace photobook::downloader
{

namespace
{

using fakes::FakeServer;
using server_client::Media;

const QString serverUrl = QStringLiteral("https://photos.example.org");

QString fileUrl(int mediaId)
{
    return serverUrl + QStringLiteral("/api/v1/media/%1/file").arg(mediaId);
}

Media video(int id, const QString& name, qint64 size)
{
    Media media;
    media.id = id;
    media.originalFilename = name;
    media.fileSize = size;
    media.mediaKind = server_client::MediaKind::Video;
    return media;
}

const Media walk = video(5, QStringLiteral("walk.mp4"), 100);
const Media waves = video(6, QStringLiteral("waves.mp4"), 300);

}  // namespace

class TestDownloader : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void downloadsOneFileAfterAnother();
    void countsTheBytesOfTheRun();
    void addsFilesToARunningRun();
    void goesOnAfterAFailure();
    void stopsAndLeavesNothingBehind();
    void stopsWhenTheUserLogsOut();
    void leavesNothingBehindWhenDestroyed();
    void saysNothingWhileDestroyed();
    void remembersTheFolder();
    void remembersAFolderChosenInSettings();
    void startsInTheDownloadsFolder();

private:
    QStringList filesInTarget() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<QTemporaryDir> m_target;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<connection::Connection> m_connection;
    std::unique_ptr<Downloader> m_downloader;
};

void TestDownloader::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

void TestDownloader::init()
{
    m_downloader.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_target = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    m_server->answer("GET", fileUrl(5), fakes::response(200, QByteArray(100, 'w')));
    m_server->answer("GET", fileUrl(6), fakes::response(200, QByteArray(300, 'v')));
    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_downloader = std::make_unique<Downloader>(m_connection.get(), m_settings.get());
}

QStringList TestDownloader::filesInTarget() const
{
    return QDir(m_target->path()).entryList(QDir::Files | QDir::Hidden, QDir::Name);
}

void TestDownloader::downloadsOneFileAfterAnother()
{
    m_server->holdAnswers = true;
    QSignalSpy finished(m_downloader.get(), &Downloader::finished);

    m_downloader->download({walk, waves}, QUrl::fromLocalFile(m_target->path()));

    QVERIFY(m_downloader->isRunning());
    QCOMPARE(m_downloader->filesInRun(), 2);
    QCOMPARE(m_downloader->currentFileName(), QStringLiteral("walk.mp4"));
    QCOMPARE(m_server->requests.last().url.path(), QStringLiteral("/api/v1/media/5/file"));
    const qsizetype requestsAtFirst = m_server->requests.size();
    m_server->releaseAnswers();
    QTRY_COMPARE(m_server->requests.size(), requestsAtFirst + 1);  // the second only after the first
    QCOMPARE(m_server->requests.last().url.path(), QStringLiteral("/api/v1/media/6/file"));
    QCOMPARE(m_downloader->filesDoneInRun(), 1);
    QCOMPARE(m_downloader->currentFileName(), QStringLiteral("waves.mp4"));
    m_server->releaseAnswers();

    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!m_downloader->isRunning());
    QCOMPARE(
        finished.first().at(0).toStringList(),
        QStringList({m_target->filePath(QStringLiteral("walk.mp4")), m_target->filePath(QStringLiteral("waves.mp4"))}));
    QVERIFY(finished.first().at(1).toStringList().isEmpty());
    QCOMPARE(finished.first().at(2).toBool(), false);
    QCOMPARE(filesInTarget(), QStringList({QStringLiteral("walk.mp4"), QStringLiteral("waves.mp4")}));
}

// By bytes, so a large file moves it more than a small one
void TestDownloader::countsTheBytesOfTheRun()
{
    m_server->holdAnswers = true;
    m_downloader->download({walk, waves}, QUrl::fromLocalFile(m_target->path()));
    QCOMPARE(m_downloader->runProgress(), 0.0);

    m_server->releaseAnswers();

    QTRY_COMPARE(m_downloader->filesDoneInRun(), 1);
    QCOMPARE(m_downloader->runProgress(), 0.25);  // 100 of 400 bytes
}

void TestDownloader::addsFilesToARunningRun()
{
    m_server->holdAnswers = true;
    QSignalSpy finished(m_downloader.get(), &Downloader::finished);
    m_downloader->download({walk}, QUrl::fromLocalFile(m_target->path()));

    m_downloader->download({waves}, QUrl::fromLocalFile(m_target->path()));

    QCOMPARE(m_downloader->filesInRun(), 2);
    m_server->releaseAnswers();
    QTRY_COMPARE(m_downloader->filesDoneInRun(), 1);
    m_server->releaseAnswers();
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(0).toStringList().size(), 2);
}

void TestDownloader::goesOnAfterAFailure()
{
    m_server->answer("GET", fileUrl(5), fakes::problem(404, "not_found"));
    QSignalSpy finished(m_downloader.get(), &Downloader::finished);

    m_downloader->download({walk, waves}, QUrl::fromLocalFile(m_target->path()));

    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(0).toStringList(), QStringList{m_target->filePath(QStringLiteral("waves.mp4"))});
    const QStringList failures = finished.first().at(1).toStringList();
    QCOMPARE(failures.size(), 1);
    QVERIFY(failures.first().startsWith(QStringLiteral("walk.mp4: ")));
    QCOMPARE(filesInTarget(), QStringList{QStringLiteral("waves.mp4")});
}

// The rest of the queue is never asked for.
void TestDownloader::stopsAndLeavesNothingBehind()
{
    m_server->holdAnswers = true;
    QSignalSpy finished(m_downloader.get(), &Downloader::finished);
    m_downloader->download({walk, waves}, QUrl::fromLocalFile(m_target->path()));
    QCOMPARE(filesInTarget(), QStringList{QStringLiteral("walk.mp4.part")});

    m_downloader->stop();

    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(2).toBool(), true);
    QVERIFY(!m_downloader->isRunning());
    QCOMPARE(m_downloader->filesInRun(), 0);
    m_server->releaseAnswers();
    QTest::qWait(50);
    QVERIFY(filesInTarget().isEmpty());
    QCOMPARE(m_server->requestsTo("GET", fileUrl(6)).size(), 0);
}

void TestDownloader::stopsWhenTheUserLogsOut()
{
    m_server->holdAnswers = true;
    QSignalSpy finished(m_downloader.get(), &Downloader::finished);
    m_downloader->download({walk, waves}, QUrl::fromLocalFile(m_target->path()));

    m_connection->logOut();

    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(2).toBool(), true);
    QVERIFY(filesInTarget().isEmpty());
}

// As when the app quits during a download
void TestDownloader::leavesNothingBehindWhenDestroyed()
{
    m_server->holdAnswers = true;
    m_downloader->download({walk}, QUrl::fromLocalFile(m_target->path()));
    QCOMPARE(filesInTarget(), QStringList{QStringLiteral("walk.mp4.part")});

    m_downloader.reset();

    QVERIFY(filesInTarget().isEmpty());
}

// The app's pages may be watching it; they must not hear from it half destroyed.
void TestDownloader::saysNothingWhileDestroyed()
{
    m_server->holdAnswers = true;
    m_downloader->download({walk, waves}, QUrl::fromLocalFile(m_target->path()));
    int signalsHeard = 0;
    const auto heard = [&signalsHeard]() { ++signalsHeard; };
    connect(m_downloader.get(), &Downloader::finished, this, heard);
    connect(m_downloader.get(), &Downloader::runningChanged, this, heard);
    connect(m_downloader.get(), &Downloader::progressChanged, this, heard);
    connect(m_downloader.get(), &Downloader::runProgressChanged, this, heard);

    m_downloader.reset();
    QTest::qWait(20);

    QCOMPARE(signalsHeard, 0);
    QVERIFY(filesInTarget().isEmpty());
}

void TestDownloader::remembersTheFolder()
{
    m_downloader->download({walk}, QUrl::fromLocalFile(m_target->path()));

    QCOMPARE(m_downloader->folder(), QUrl::fromLocalFile(m_target->path()));
    const Downloader later(m_connection.get(), m_settings.get());
    QCOMPARE(later.folder(), QUrl::fromLocalFile(m_target->path()));
}

// The download's folder dialog starts there.
void TestDownloader::remembersAFolderChosenInSettings()
{
    QSignalSpy changed(m_downloader.get(), &Downloader::folderChanged);

    m_downloader->setFolder(QUrl::fromLocalFile(m_target->path()));

    QCOMPARE(changed.count(), 1);
    QCOMPARE(m_downloader->folderPath(), QDir::toNativeSeparators(m_target->path()));
    const Downloader later(m_connection.get(), m_settings.get());
    QCOMPARE(later.folder(), QUrl::fromLocalFile(m_target->path()));
}

// Also when the remembered folder is gone
void TestDownloader::startsInTheDownloadsFolder()
{
    const QUrl downloads = QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    QCOMPARE(m_downloader->folder(), downloads);

    m_settings->setDownloadFolder(m_folder->filePath(QStringLiteral("gone")));

    QCOMPARE(m_downloader->folder(), downloads);
}

}  // namespace photobook::downloader

QTEST_GUILESS_MAIN(photobook::downloader::TestDownloader)

#include "TestDownloader.moc"
