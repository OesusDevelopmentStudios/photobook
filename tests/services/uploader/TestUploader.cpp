/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "Connection.hpp"
#include "Namespaces.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "UploadTagEditor.hpp"
#include "Uploader.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/FakeTrash.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"
#include "fakes/WebServer.hpp"

namespace photobook::uploader
{

namespace
{

using connection::Connection;
using fakes::FakeServer;
using server_client::HttpRequest;
using FileState = Uploader::FileState;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString mediaUrl = serverUrl + QStringLiteral("/api/v1/media");
const QString variantsUrl = mediaUrl + QStringLiteral("/variants");
const QString serverInfoUrl = serverUrl + QStringLiteral("/api/v1/server/info");
const QString albumsUrl = serverUrl + QStringLiteral("/api/v1/albums");

server_client::HttpResponse serverInfo(bool videoSupport)
{
    return fakes::jsonResponse(200,
                               {{QStringLiteral("name"), QStringLiteral("photobook-db")},
                                {QStringLiteral("version"), QStringLiteral("0.4.0")},
                                {QStringLiteral("api_version"), 1},
                                {QStringLiteral("setup_required"), false},
                                {QStringLiteral("video_support"), videoSupport}});
}

QJsonObject metadataOf(const HttpRequest& request)
{
    return QJsonDocument::fromJson(request.form->fields.at(0).second).object();
}

server_client::HttpResponse duplicate(const QString& sha256, const QJsonValue& existingImageId)
{
    QJsonObject problem{{QStringLiteral("type"), QStringLiteral("about:blank")},
                        {QStringLiteral("title"), QStringLiteral("Image already exists")},
                        {QStringLiteral("status"), 409},
                        {QStringLiteral("code"), QStringLiteral("duplicate_media")},
                        {QStringLiteral("sha256"), sha256}};
    if (!existingImageId.isUndefined())
    {
        problem.insert(QStringLiteral("existing_media_id"), existingImageId);
    }

    return fakes::jsonResponse(409, problem);
}

// The server's answer, by the file's name: new, not an image, a duplicate it names, a duplicate the user may
// not see, or a duplicate of another file.
server_client::HttpResponse answerFor(const HttpRequest& request)
{
    const QString fileName = request.form->fileName;
    const QString sha256 = metadataOf(request).value(QStringLiteral("client_sha256")).toString();
    if (fileName == QLatin1String("notes.png"))
    {
        return fakes::problem(415, "unsupported_media_type");
    }

    if (fileName == QLatin1String("copy.jpg"))
    {
        return duplicate(sha256, 5);
    }

    if (fileName == QLatin1String("hidden_copy.jpg"))
    {
        return duplicate(sha256, QJsonValue::Undefined);
    }

    if (fileName == QLatin1String("other_copy.jpg"))
    {
        return duplicate(QString(64, QLatin1Char('f')), 6);
    }

    if (fileName.startsWith(QLatin1String("new_")))  // e.g. new_12.jpg becomes item 12
    {
        return fakes::jsonResponse(201, fakes::imageJson(fileName.sliced(4).section(QLatin1Char('.'), 0, 0).toInt()));
    }

    return fakes::jsonResponse(201, fakes::imageJson(1));
}

}  // namespace

class TestUploader : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void listsTheFilesToUpload();
    void countsTheFilesStillWaiting();
    void countsTheFilesOfARun();
    void measuresTheProgressInBytes();
    void addsAFolderWithOrWithoutSubfolders();
    void addsDroppedFilesAndFolders();
    void listsADroppedWebAddressWithoutFetchingIt();
    void fetchesAWebImageWhenItsTurnComes();
    void failsAWebAddressThatIsNoImage();
    void fetchesAgainWhatTheServerRefused();
    void sendsOneFileAtATimeWithTheTags();
    void tellsHowEachFileWent();
    void sendsVideosToAServerThatTakesThem();
    void failsVideosAtOnceWhenTheServerTakesNone();
    void addsTheTagsToADuplicate();
    void reportsADuplicateItCannotSee();
    void failsADuplicateOfAnotherFile();
    void sendsNothingMoreAfterALogout();
    void stopsAfterTheCurrentFileWhenCancelled();
    void sendsNothingWhenATagIsRefused();
    void makesTheNewAlbumBeforeTheFiles();
    void sendsNothingWhenTheAlbumIsRefused();
    void startsNothingIfTheFilesWentMeanwhile();
    void keepsTheTagsWhileSending();
    void keepsTheListWhileSending();
    void keepsFilesAddedWhileSendingForTheNextUpload();
    void keepsTheOriginalsByDefault();
    void trashesOnlyWhatTheServerHas();
    void trashesOnlyAfterTheServerAnswers();
    void keepsTheStateWhenTheTrashFails();
    void startsAfreshWhenEveryFileMadeIt();
    void keepsTheFailedFilesAndTheTags();
    void sendsTheFailedFilesAgain();
    void dropsTheFilesWithAProblemOnTheNextUpload();
    void keepsTheOutcomeUntilDismissed();
    void linksTheFilesInTheOrderOfTheList();
    void linksNothingUnasked();
    void linksNothingToASingleFile();
    void linksNothingToTheSameItem();
    void linksAFailedFileOnceItMakesIt();
    void linksNewFilesWithThoseOfAFailedFile();
    void linksWhatIsSentAfterACancel();
    void tellsWhyTheFilesAreNotLinked();

private:
    void useWebFetcher();
    QUrl fileNamed(const QString& relativePath);
    QUrl fileOfSize(const QString& name, qsizetype bytes);
    QString pathOf(const QString& relativePath) const;
    QList<FileState> states() const;
    void uploadAndWait();
    // The media ids of each request to link, one list per request
    QList<QJsonArray> links() const;

    std::unique_ptr<fakes::WebServer> m_web;
    std::unique_ptr<QTemporaryDir> m_droppedFolder;
    std::unique_ptr<local_media::WebMediaFetcher> m_webFetcher;
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<tag_editor::Namespaces> m_namespaces;
    std::unique_ptr<tag_editor::UploadTagEditor> m_tagEditor;
    std::shared_ptr<fakes::TrashCan> m_trashCan;
    std::unique_ptr<Uploader> m_uploader;
};

void TestUploader::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

// Logged in from the last run, to a server that takes videos; the upload's tag is general:beach.
void TestUploader::init()
{
    m_uploader.reset();
    m_tagEditor.reset();
    m_namespaces.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    m_server->answer("GET", serverInfoUrl, serverInfo(true));
    m_server->answerWith("POST", mediaUrl, answerFor);
    m_server->answer("POST",
                     mediaUrl + QStringLiteral("/bulk-tags"),
                     fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray{fakes::imageJson(5)}}}));

    m_server->answer(
        "POST", variantsUrl, fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray{fakes::imageJson(5)}}}));

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_namespaces = std::make_unique<tag_editor::Namespaces>(m_connection.get());
    m_tagEditor = std::make_unique<tag_editor::UploadTagEditor>(m_connection.get(), m_namespaces.get());
    QVERIFY(m_tagEditor->addTag(QStringLiteral("general"), QStringLiteral("beach")));
    m_trashCan = std::make_shared<fakes::TrashCan>();
    m_uploader = std::make_unique<Uploader>(
        m_connection.get(), m_tagEditor.get(), std::make_unique<fakes::FakeTrash>(m_trashCan));
}

// A file of the test folder, created with its own content
QUrl TestUploader::fileNamed(const QString& relativePath)
{
    const QString path = m_folder->filePath(relativePath);
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
    {
        qFatal("Could not create test file %s", qPrintable(path));
    }

    file.write(relativePath.toUtf8());
    return QUrl::fromLocalFile(path);
}

QUrl TestUploader::fileOfSize(const QString& name, qsizetype bytes)
{
    const QUrl url = fileNamed(name);
    QFile file(url.toLocalFile());
    if (!file.open(QIODevice::WriteOnly) || file.write(QByteArray(bytes, 'x')) != bytes)
    {
        qFatal("Could not write test file %s", qPrintable(name));
    }

    return url;
}

QString TestUploader::pathOf(const QString& relativePath) const
{
    return m_folder->filePath(relativePath);
}

QList<FileState> TestUploader::states() const
{
    QList<FileState> states;
    for (int row = 0; row < m_uploader->rowCount(); ++row)
    {
        states.append(m_uploader->data(m_uploader->index(row), Uploader::StateRole).value<FileState>());
    }

    return states;
}

void TestUploader::uploadAndWait()
{
    QSignalSpy finished(m_uploader.get(), &Uploader::finished);
    m_uploader->start();
    QVERIFY(finished.wait() || finished.count() == 1);
}

void TestUploader::listsTheFilesToUpload()
{
    const QUrl beach = fileNamed(QStringLiteral("holiday/beach.jpg"));

    m_uploader->addFiles({beach, fileNamed(QStringLiteral("sunset.jpg")), beach});

    QCOMPARE(m_uploader->count(), 2);  // each file once
    const QModelIndex first = m_uploader->index(0);
    QCOMPARE(first.data(Uploader::FileNameRole).toString(), QStringLiteral("beach.jpg"));
    QCOMPARE(first.data(Uploader::FolderRole).toString(), m_folder->filePath(QStringLiteral("holiday")));
    QCOMPARE(first.data(Uploader::StateRole).value<FileState>(), FileState::Waiting);
}

void TestUploader::countsTheFilesStillWaiting()
{
    QSignalSpy progress(m_uploader.get(), &Uploader::progressChanged);

    m_uploader->addFiles({fileNamed(QStringLiteral("notes.png")), fileNamed(QStringLiteral("beach.jpg"))});

    QCOMPARE(m_uploader->waitingCount(), 2);
    QVERIFY(!progress.isEmpty());

    uploadAndWait();
    m_uploader->addFiles({fileNamed(QStringLiteral("sunset.jpg"))});

    QCOMPARE(m_uploader->waitingCount(), 2);  // the new one, and the failed one again
}

// For the progress of an upload: an earlier run's files do not count.
void TestUploader::countsTheFilesOfARun()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("dog.jpg"))});
    uploadAndWait();
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg")), fileNamed(QStringLiteral("sunset.jpg"))});
    m_server->holdAnswers = true;

    m_uploader->start();

    QCOMPARE(m_uploader->filesInRun(), 2);
    QCOMPARE(m_uploader->filesDoneInRun(), 0);
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 2);  // dog.jpg, then beach.jpg
    m_server->releaseAnswers();
    QTRY_COMPARE(m_uploader->filesDoneInRun(), 1);
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 3);
    m_server->releaseAnswers();
    QTRY_VERIFY(!m_uploader->isRunning());
    QCOMPARE(m_uploader->filesDoneInRun(), 2);
}

// By the bytes sent, so that a large file moves it while it is sent. The server's progress is played here.
void TestUploader::measuresTheProgressInBytes()
{
    m_uploader->addFiles({fileOfSize(QStringLiteral("clip.mp4"), 300), fileOfSize(QStringLiteral("beach.jpg"), 100)});
    m_server->holdAnswers = true;
    QCOMPARE(m_uploader->runProgress(), 0.0);

    m_uploader->start();
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);
    QCOMPARE(m_uploader->currentFileName(), QStringLiteral("clip.mp4"));
    QCOMPARE(m_uploader->runProgress(), 0.0);

    m_server->requestsTo("POST", mediaUrl).last().form->onProgress(50, 100);  // half of clip.mp4
    QCOMPARE(m_uploader->runProgress(), 150.0 / 400.0);

    m_server->releaseAnswers();
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 2);
    QCOMPARE(m_uploader->currentFileName(), QStringLiteral("beach.jpg"));
    QCOMPARE(m_uploader->runProgress(), 300.0 / 400.0);

    m_server->releaseAnswers();
    QTRY_VERIFY(!m_uploader->isRunning());
    QCOMPARE(m_uploader->runProgress(), 1.0);
    QCOMPARE(m_uploader->currentFileName(), QString());
}

void TestUploader::addsAFolderWithOrWithoutSubfolders()
{
    fileNamed(QStringLiteral("holiday/beach.jpg"));
    fileNamed(QStringLiteral("holiday/day2/sunset.jpg"));
    const QUrl holiday = QUrl::fromLocalFile(m_folder->filePath(QStringLiteral("holiday")));

    m_uploader->addFolder(holiday, false);
    QVERIFY(m_uploader->isFindingFiles());
    QTRY_VERIFY(!m_uploader->isFindingFiles());
    QCOMPARE(m_uploader->count(), 1);

    m_uploader->addFolder(holiday, true);
    QTRY_COMPARE(m_uploader->count(), 2);  // the subfolder's image; beach.jpg was listed already
}

// The uploader of init(), with a fetcher of dropped web images and a web server
void TestUploader::useWebFetcher()
{
    m_web = std::make_unique<fakes::WebServer>();
    m_droppedFolder = std::make_unique<QTemporaryDir>();
    m_webFetcher = std::make_unique<local_media::WebMediaFetcher>(m_droppedFolder->path());
    m_uploader = std::make_unique<Uploader>(
        m_connection.get(), m_tagEditor.get(), std::make_unique<fakes::FakeTrash>(m_trashCan), m_webFetcher.get());
}

// What cannot be read is counted, for the page to say so.
void TestUploader::addsDroppedFilesAndFolders()
{
    fileNamed(QStringLiteral("holiday/beach.jpg"));
    fileNamed(QStringLiteral("holiday/day2/sunset.jpg"));
    const QList<QUrl> dropped{
        fileNamed(QStringLiteral("dog.jpg")),
        QUrl::fromLocalFile(m_folder->filePath(QStringLiteral("holiday"))),
        QUrl::fromLocalFile(QStringLiteral("/run/user/1000/doc/a1b2c3/lake.jpg")),  // another app's document
        QUrl(QStringLiteral("https://example.org/lake.jpg")),
    };

    QCOMPARE(m_uploader->addDropped(dropped, true), 2);

    QTRY_VERIFY(!m_uploader->isFindingFiles());
    QStringList names;
    for (int row = 0; row < m_uploader->count(); ++row)
    {
        names.append(m_uploader->index(row).data(Uploader::FileNameRole).toString());
    }

    names.sort();
    QCOMPARE(names,
             QStringList({QStringLiteral("beach.jpg"), QStringLiteral("dog.jpg"), QStringLiteral("sunset.jpg")}));
}

// Named after the address, its host as the folder; nothing is fetched before the upload starts.
void TestUploader::listsADroppedWebAddressWithoutFetchingIt()
{
    useWebFetcher();

    QCOMPARE(m_uploader->addDropped({m_web->url(QStringLiteral("/art/lake.png"))}, false), 0);

    QCOMPARE(m_uploader->count(), 1);
    const QModelIndex row = m_uploader->index(0);
    QCOMPARE(row.data(Uploader::FileNameRole).toString(), QStringLiteral("lake.png"));
    QCOMPARE(row.data(Uploader::FolderRole).toString(), QStringLiteral("127.0.0.1"));
    QCOMPARE(row.data(Uploader::StateRole).value<FileState>(), FileState::Waiting);
    QTest::qWait(50);
    QVERIFY(m_web->requests.isEmpty());
}

// Sent as a file, then deleted: a fetched copy is no original, so it never goes to the trash.
void TestUploader::fetchesAWebImageWhenItsTurnComes()
{
    useWebFetcher();
    m_web->answers.insert("/art/lake.png", fakes::webAnswer("image/png", "png bytes"));
    m_uploader->setMoveOriginalsToTrash(true);
    m_uploader->addDropped({m_web->url(QStringLiteral("/art/lake.png"))}, false);

    m_uploader->start();

    QTRY_VERIFY(!m_uploader->isRunning());
    const QList<HttpRequest> uploads = m_server->requestsTo("POST", mediaUrl);
    QCOMPARE(uploads.size(), 1);
    QCOMPARE(uploads.first().form->fileName, QStringLiteral("lake.png"));
    QCOMPARE(metadataOf(uploads.first()).value(QStringLiteral("tags")).toArray(),
             QJsonArray{QStringLiteral("general:beach")});
    QCOMPARE(m_uploader->outcomeUploaded(), 1);
    QVERIFY(m_trashCan->files.isEmpty());
    QVERIFY(QDir(m_droppedFolder->path()).isEmpty());
}

void TestUploader::failsAWebAddressThatIsNoImage()
{
    useWebFetcher();
    m_web->answers.insert("/gallery", fakes::webAnswer("text/html", "<html></html>"));
    m_uploader->addDropped({m_web->url(QStringLiteral("/gallery"))}, false);

    m_uploader->start();

    QTRY_VERIFY(!m_uploader->isRunning());
    QCOMPARE(states(), QList<FileState>{FileState::Failed});
    QCOMPARE(m_uploader->index(0).data(Uploader::MessageRole).toString(),
             QStringLiteral("The dropped address is not a photo or video."));
    QVERIFY(m_server->requestsTo("POST", mediaUrl).isEmpty());
}

// The copy goes whichever way it went; a new try fetches it again.
void TestUploader::fetchesAgainWhatTheServerRefused()
{
    useWebFetcher();
    m_web->answers.insert("/notes.png", fakes::webAnswer("image/png", "png"));  // the server refuses notes.png
    m_uploader->addDropped({m_web->url(QStringLiteral("/notes.png"))}, false);

    m_uploader->start();
    QTRY_VERIFY(!m_uploader->isRunning());
    QCOMPARE(states(), QList<FileState>{FileState::Failed});
    QVERIFY(QDir(m_droppedFolder->path()).isEmpty());
    QCOMPARE(m_uploader->index(0).data(Uploader::FileNameRole).toString(), QStringLiteral("notes.png"));

    m_uploader->start();
    QTRY_VERIFY(!m_uploader->isRunning());

    QCOMPARE(m_web->requests.size(), 2);
    QVERIFY(QDir(m_droppedFolder->path()).isEmpty());
}

void TestUploader::sendsOneFileAtATimeWithTheTags()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg")), fileNamed(QStringLiteral("sunset.jpg"))});
    m_server->holdAnswers = true;

    m_uploader->start();

    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);
    QTest::qWait(50);
    QCOMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);  // the next waits for this answer
    const QJsonObject metadata = metadataOf(m_server->requestsTo("POST", mediaUrl).first());
    QCOMPARE(metadata.value(QStringLiteral("original_filename")).toString(), QStringLiteral("beach.jpg"));
    QCOMPARE(metadata.value(QStringLiteral("tags")).toArray(), QJsonArray{QStringLiteral("general:beach")});
    QCOMPARE(metadata.value(QStringLiteral("client_sha256")).toString().size(), 64);
    QVERIFY(metadata.contains(QStringLiteral("file_mtime")));

    m_server->releaseAnswers();
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 2);
    m_server->releaseAnswers();
    QTRY_VERIFY(!m_uploader->isRunning());
}

// A failure does not stop the others.
void TestUploader::tellsHowEachFileWent()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("notes.png")), fileNamed(QStringLiteral("beach.jpg"))});
    m_server->holdAnswers = true;
    m_uploader->start();
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);
    m_server->releaseAnswers();
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 2);

    QCOMPARE(states(), QList<FileState>({FileState::Failed, FileState::Uploading}));
    QVERIFY(!m_uploader->index(0).data(Uploader::MessageRole).toString().isEmpty());
    m_server->releaseAnswers();
    QTRY_VERIFY(!m_uploader->isRunning());
    QCOMPARE(m_uploader->outcomeUploaded(), 1);
    QCOMPARE(m_uploader->outcomeFailed(), 1);
}

void TestUploader::sendsVideosToAServerThatTakesThem()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("clip.mp4")), fileNamed(QStringLiteral("beach.jpg"))});

    uploadAndWait();

    QCOMPARE(m_server->requestsTo("POST", mediaUrl).size(), 2);
    QCOMPARE(m_uploader->outcomeUploaded(), 2);
}

// Not sent: it would be refused, after perhaps gigabytes. It stays in the list as failed, as for other reasons.
void TestUploader::failsVideosAtOnceWhenTheServerTakesNone()
{
    m_server->answer("GET", serverInfoUrl, serverInfo(false));
    fakes::logIn(*m_connection);
    QVERIFY(!m_connection->hasVideoSupport());
    m_uploader->addFiles({fileNamed(QStringLiteral("clip.mp4")), fileNamed(QStringLiteral("beach.jpg"))});

    uploadAndWait();

    const QList<HttpRequest> sent = m_server->requestsTo("POST", mediaUrl);
    QCOMPARE(sent.size(), 1);
    QCOMPARE(sent.first().form->fileName, QStringLiteral("beach.jpg"));
    QCOMPARE(states(), QList<FileState>({FileState::Failed}));
    QCOMPARE(m_uploader->index(0).data(Uploader::FileNameRole).toString(), QStringLiteral("clip.mp4"));
    QCOMPARE(m_uploader->index(0).data(Uploader::MessageRole).toString(),
             QStringLiteral("This server does not take videos."));
    QCOMPARE(m_uploader->outcomeUploaded(), 1);
    QCOMPARE(m_uploader->outcomeFailed(), 1);
}

// So the upload's tags apply to every file of it, new or not
void TestUploader::addsTheTagsToADuplicate()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("copy.jpg"))});

    uploadAndWait();

    QCOMPARE(m_uploader->outcomeAlreadyThere(), 1);
    const QList<HttpRequest> tagChanges = m_server->requestsTo("POST", mediaUrl + QStringLiteral("/bulk-tags"));
    QCOMPARE(tagChanges.size(), 1);
    const QJsonObject body = QJsonDocument::fromJson(tagChanges.first().body).object();
    QCOMPARE(body.value(QStringLiteral("media_ids")).toArray(), QJsonArray{5});
    QCOMPARE(body.value(QStringLiteral("add_tags")).toArray(), QJsonArray{QStringLiteral("general:beach")});
}

// The server does not say which image it is, as the user may not see it.
void TestUploader::reportsADuplicateItCannotSee()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("hidden_copy.jpg"))});

    uploadAndWait();

    QCOMPARE(m_uploader->outcomeAlreadyThere(), 1);
    QVERIFY(m_server->requestsTo("POST", mediaUrl + QStringLiteral("/bulk-tags")).isEmpty());
}

// Not the same SHA-256: this file is not on the server.
void TestUploader::failsADuplicateOfAnotherFile()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("other_copy.jpg"))});

    uploadAndWait();

    QCOMPARE(states(), QList<FileState>{FileState::Failed});
    QVERIFY(m_server->requestsTo("POST", mediaUrl + QStringLiteral("/bulk-tags")).isEmpty());
}

void TestUploader::sendsNothingMoreAfterALogout()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("copy.jpg")), fileNamed(QStringLiteral("sunset.jpg"))});
    m_server->holdAnswers = true;
    QSignalSpy finished(m_uploader.get(), &Uploader::finished);
    m_uploader->start();
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);

    m_connection->logOut();
    m_server->holdAnswers = false;
    m_server->releaseAnswers();

    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(states(), QList<FileState>({FileState::AlreadyThere, FileState::Failed}));
    QCOMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);
    QVERIFY(m_server->requestsTo("POST", mediaUrl + QStringLiteral("/bulk-tags")).isEmpty());
    for (int row = 0; row < m_uploader->rowCount(); ++row)
    {
        const QString message = m_uploader->index(row).data(Uploader::MessageRole).toString();
        QVERIFY2(message.contains(QStringLiteral("Not connected to the server.")), qPrintable(message));
    }
}

void TestUploader::stopsAfterTheCurrentFileWhenCancelled()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg")), fileNamed(QStringLiteral("sunset.jpg"))});
    m_server->holdAnswers = true;
    QSignalSpy finished(m_uploader.get(), &Uploader::finished);
    m_uploader->start();
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);

    m_uploader->cancel();
    m_server->releaseAnswers();

    QTRY_COMPARE(finished.count(), 1);
    // The one sent left the list; the rest keeps its tags.
    QCOMPARE(states(), QList<FileState>{FileState::Waiting});
    QCOMPARE(m_tagEditor->tagsToUpload(), QStringList{QStringLiteral("general:beach")});
    QCOMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);
}

void TestUploader::sendsNothingWhenATagIsRefused()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg"))});
    m_tagEditor->setTypedName(QStringLiteral("general"), QStringLiteral("sand,sea"));

    m_uploader->start();

    QVERIFY(!m_uploader->isRunning());
    QVERIFY(!m_tagEditor->errorMessage().isEmpty());
    QTest::qWait(50);
    QVERIFY(m_server->requestsTo("POST", mediaUrl).isEmpty());
}

void TestUploader::makesTheNewAlbumBeforeTheFiles()
{
    m_server->answerWith("POST", albumsUrl, [](const HttpRequest&) {
        return fakes::jsonResponse(
            201, fakes::albumJson(QStringLiteral("party"), 0, 0, QStringLiteral("2026-11-20T18:03:11Z")));
    });
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg"))});
    QVERIFY(m_tagEditor->addNewAlbum(QStringLiteral("party"), QStringLiteral("Party"), {}));
    QSignalSpy finished(m_uploader.get(), &Uploader::finished);

    m_uploader->start();

    QTRY_COMPARE(finished.count(), 1);
    QStringList posts;
    for (const HttpRequest& request : m_server->requests)
    {
        if (request.method == "POST")
        {
            posts.append(request.url.path());
        }
    }

    QCOMPARE(posts, QStringList({QStringLiteral("/api/v1/albums"), QStringLiteral("/api/v1/media")}));
}

void TestUploader::sendsNothingWhenTheAlbumIsRefused()
{
    m_server->answerWith("POST", albumsUrl, [](const HttpRequest&) { return fakes::problem(409, "album_exists"); });
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg"))});
    m_tagEditor->addNewAlbum(QStringLiteral("party"), {}, {});

    m_uploader->start();

    QTRY_VERIFY(!m_tagEditor->errorMessage().isEmpty());
    QVERIFY(!m_uploader->isRunning());
    QTest::qWait(50);
    QVERIFY(m_server->requestsTo("POST", mediaUrl).isEmpty());
    QCOMPARE(states(), QList<FileState>{FileState::Waiting});
}

// Removed while the album was made
void TestUploader::startsNothingIfTheFilesWentMeanwhile()
{
    m_server->answerWith("POST", albumsUrl, [](const HttpRequest&) {
        return fakes::jsonResponse(
            201, fakes::albumJson(QStringLiteral("party"), 0, 0, QStringLiteral("2026-11-20T18:03:11Z")));
    });
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg"))});
    m_tagEditor->addNewAlbum(QStringLiteral("party"), {}, {});
    QSignalSpy finished(m_uploader.get(), &Uploader::finished);
    m_server->holdAnswers = true;
    m_uploader->start();
    QTRY_COMPARE(m_server->requestsTo("POST", albumsUrl).size(), 1);

    m_uploader->removeFile(0);
    m_server->releaseAnswers();

    QTRY_VERIFY(!m_tagEditor->isBusy());
    QTest::qWait(50);
    QCOMPARE(finished.count(), 0);  // no upload of nothing, which would also take the tags away
    QCOMPARE(m_tagEditor->tagsToUpload(),
             QStringList({QStringLiteral("general:beach"), QStringLiteral("album:party")}));
    QVERIFY(m_server->requestsTo("POST", mediaUrl).isEmpty());
}

void TestUploader::keepsTheTagsWhileSending()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg"))});
    m_server->holdAnswers = true;

    m_uploader->start();
    QVERIFY(m_tagEditor->isBusy());

    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);
    m_server->releaseAnswers();
    QTRY_VERIFY(!m_uploader->isRunning());
    QVERIFY(!m_tagEditor->isBusy());
}

void TestUploader::keepsTheListWhileSending()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg"))});
    m_server->holdAnswers = true;
    m_uploader->start();

    m_uploader->removeFile(0);
    m_uploader->clear();

    QCOMPARE(m_uploader->count(), 1);
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);
    m_server->releaseAnswers();
    QTRY_VERIFY(!m_uploader->isRunning());
    QCOMPARE(m_uploader->count(), 0);  // it made it
}

// Dropped elsewhere in the app, or a folder listed late: they wait for an upload of their own, with its own tags.
void TestUploader::keepsFilesAddedWhileSendingForTheNextUpload()
{
    fileNamed(QStringLiteral("holiday/sunset.jpg"));
    m_uploader->addFiles({fileOfSize(QStringLiteral("beach.jpg"), 100)});
    m_server->holdAnswers = true;
    m_uploader->start();
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);

    m_uploader->addFiles({fileOfSize(QStringLiteral("dog.jpg"), 300)});
    m_uploader->addFolder(QUrl::fromLocalFile(pathOf(QStringLiteral("holiday"))), false);
    QTRY_VERIFY(!m_uploader->isFindingFiles());

    QCOMPARE(m_uploader->filesInRun(), 1);
    QCOMPARE(m_uploader->filesDoneInRun(), 0);
    m_server->requestsTo("POST", mediaUrl).last().form->onProgress(50, 100);
    QCOMPARE(m_uploader->runProgress(), 0.5);
    m_server->releaseAnswers();
    QTRY_VERIFY(!m_uploader->isRunning());

    QCOMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);
    QCOMPARE(m_uploader->filesDoneInRun(), 1);
    QCOMPARE(m_uploader->runProgress(), 1.0);
    QCOMPARE(m_uploader->outcomeUploaded(), 1);
    QCOMPARE(states(), (QList<FileState>{FileState::Waiting, FileState::Waiting}));
    QCOMPARE(m_uploader->waitingCount(), 2);
}

void TestUploader::keepsTheOriginalsByDefault()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg")), fileNamed(QStringLiteral("copy.jpg"))});

    uploadAndWait();

    QCOMPARE(m_uploader->outcomeUploaded(), 1);
    QCOMPARE(m_uploader->outcomeAlreadyThere(), 1);
    QVERIFY(m_trashCan->files.isEmpty());
}

// New, or the same SHA-256 on the server: only those originals may go.
void TestUploader::trashesOnlyWhatTheServerHas()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg")),
                          fileNamed(QStringLiteral("copy.jpg")),
                          fileNamed(QStringLiteral("hidden_copy.jpg")),
                          fileNamed(QStringLiteral("notes.png")),
                          fileNamed(QStringLiteral("other_copy.jpg"))});
    m_uploader->setMoveOriginalsToTrash(true);

    uploadAndWait();

    QCOMPARE(m_trashCan->files,
             QStringList({pathOf(QStringLiteral("beach.jpg")),
                          pathOf(QStringLiteral("copy.jpg")),
                          pathOf(QStringLiteral("hidden_copy.jpg"))}));
}

void TestUploader::trashesOnlyAfterTheServerAnswers()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg"))});
    m_uploader->setMoveOriginalsToTrash(true);
    m_server->holdAnswers = true;

    m_uploader->start();
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 1);
    QTest::qWait(50);
    QVERIFY(m_trashCan->files.isEmpty());

    m_server->releaseAnswers();
    QTRY_COMPARE(m_trashCan->files, QStringList{pathOf(QStringLiteral("beach.jpg"))});
}

// The server has the files all the same; the user learns why the originals are still there.
void TestUploader::keepsTheStateWhenTheTrashFails()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg")), fileNamed(QStringLiteral("copy.jpg"))});
    m_uploader->setMoveOriginalsToTrash(true);
    m_trashCan->works = false;

    uploadAndWait();

    QCOMPARE(states(), QList<FileState>({FileState::Uploaded, FileState::AlreadyThere}));  // kept for the message
    QVERIFY(m_uploader->index(0).data(Uploader::MessageRole).toString().contains(QStringLiteral("No trash here")));
    QVERIFY(m_uploader->index(1).data(Uploader::MessageRole).toString().contains(QStringLiteral("No trash here")));
    QCOMPARE(m_uploader->waitingCount(), 0);  // not sent again
}

void TestUploader::startsAfreshWhenEveryFileMadeIt()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg")), fileNamed(QStringLiteral("copy.jpg"))});
    m_uploader->setMoveOriginalsToTrash(true);

    uploadAndWait();

    QCOMPARE(m_uploader->count(), 0);
    QVERIFY(!m_tagEditor->hasChanges());
    QVERIFY(!m_uploader->movesOriginalsToTrash());
    QVERIFY(m_uploader->hasOutcome());
    QCOMPARE(m_uploader->outcomeUploaded(), 1);
    QCOMPARE(m_uploader->outcomeAlreadyThere(), 1);
    QCOMPARE(m_uploader->outcomeFailed(), 0);
}

// So that Start can send them again with the same tags
void TestUploader::keepsTheFailedFilesAndTheTags()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg")), fileNamed(QStringLiteral("notes.png"))});
    m_uploader->setMoveOriginalsToTrash(true);

    uploadAndWait();

    QCOMPARE(states(), QList<FileState>{FileState::Failed});
    QCOMPARE(m_uploader->index(0).data(Uploader::FileNameRole).toString(), QStringLiteral("notes.png"));
    QVERIFY(!m_uploader->index(0).data(Uploader::MessageRole).toString().isEmpty());
    QCOMPARE(m_tagEditor->tagsToUpload(), QStringList{QStringLiteral("general:beach")});
    QVERIFY(m_uploader->movesOriginalsToTrash());
    QCOMPARE(m_uploader->outcomeUploaded(), 1);
    QCOMPARE(m_uploader->outcomeFailed(), 1);
}

void TestUploader::sendsTheFailedFilesAgain()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("notes.png"))});
    uploadAndWait();
    QCOMPARE(m_uploader->waitingCount(), 1);

    uploadAndWait();

    const QList<HttpRequest> uploads = m_server->requestsTo("POST", mediaUrl);
    QCOMPARE(uploads.size(), 2);
    QCOMPARE(uploads.last().form->fileName, QStringLiteral("notes.png"));
    QCOMPARE(m_uploader->outcomeFailed(), 1);  // of this upload only
}

void TestUploader::dropsTheFilesWithAProblemOnTheNextUpload()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("beach.jpg"))});
    m_uploader->setMoveOriginalsToTrash(true);
    m_trashCan->works = false;
    uploadAndWait();
    QCOMPARE(m_uploader->count(), 1);
    m_uploader->addFiles({fileNamed(QStringLiteral("sunset.jpg"))});

    uploadAndWait();

    QCOMPARE(m_server->requestsTo("POST", mediaUrl).size(), 2);  // beach.jpg was not sent again
    QCOMPARE(m_uploader->outcomeUploaded(), 1);
}

void TestUploader::keepsTheOutcomeUntilDismissed()
{
    QVERIFY(!m_uploader->hasOutcome());
    m_uploader->addFiles({fileNamed(QStringLiteral("notes.png"))});
    uploadAndWait();
    QVERIFY(m_uploader->hasOutcome());

    m_server->holdAnswers = true;
    m_uploader->start();
    QVERIFY(!m_uploader->hasOutcome());  // a new upload has none yet
    QTRY_COMPARE(m_server->requestsTo("POST", mediaUrl).size(), 2);
    m_server->releaseAnswers();
    QTRY_VERIFY(m_uploader->hasOutcome());

    m_uploader->dismissOutcome();

    QVERIFY(!m_uploader->hasOutcome());
    QCOMPARE(m_uploader->outcomeFailed(), 0);
}

QList<QJsonArray> TestUploader::links() const
{
    QList<QJsonArray> links;
    for (const HttpRequest& request : m_server->requestsTo("POST", variantsUrl))
    {
        links.append(QJsonDocument::fromJson(request.body).object().value(QStringLiteral("media_ids")).toArray());
    }

    return links;
}

// The server's copy too, but not one the user may not see.
void TestUploader::linksTheFilesInTheOrderOfTheList()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("copy.jpg")),
                          fileNamed(QStringLiteral("hidden_copy.jpg")),
                          fileNamed(QStringLiteral("new_12.jpg")),
                          fileNamed(QStringLiteral("new_11.jpg"))});
    m_uploader->setLinkAsVariants(true);
    bool runningWhenFinished = true;
    qsizetype linksWhenFinished = 0;
    connect(m_uploader.get(), &Uploader::finished, this, [&]() {
        runningWhenFinished = m_uploader->isRunning();
        linksWhenFinished = links().size();
    });

    uploadAndWait();

    QCOMPARE(links(), QList<QJsonArray>{QJsonArray({5, 12, 11})});
    QCOMPARE(linksWhenFinished, 1);  // the library loads again then
    QVERIFY(!runningWhenFinished);
    QCOMPARE(m_uploader->outcomeLinkProblem(), QString());
    QVERIFY(!m_uploader->linksAsVariants());  // afresh for the next upload
}

void TestUploader::linksNothingUnasked()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("new_11.jpg")), fileNamed(QStringLiteral("new_12.jpg"))});

    uploadAndWait();

    QCOMPARE(links().size(), 0);
}

void TestUploader::linksNothingToASingleFile()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("new_11.jpg"))});
    m_uploader->setLinkAsVariants(true);

    uploadAndWait();

    QCOMPARE(links().size(), 0);
    QCOMPARE(m_uploader->outcomeLinkProblem(), QString());
}

// Two files with the same content are one item on the server.
void TestUploader::linksNothingToTheSameItem()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("new_11.jpg")), fileNamed(QStringLiteral("new_11.copy.jpg"))});
    m_uploader->setLinkAsVariants(true);

    uploadAndWait();

    QCOMPARE(m_uploader->outcomeUploaded(), 2);
    QCOMPARE(links().size(), 0);
    QCOMPARE(m_uploader->outcomeLinkProblem(), QString());
}

// To the first of those that made it before
void TestUploader::linksAFailedFileOnceItMakesIt()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("notes.png")),
                          fileNamed(QStringLiteral("new_12.jpg")),
                          fileNamed(QStringLiteral("new_11.jpg"))});
    m_uploader->setLinkAsVariants(true);
    uploadAndWait();
    QVERIFY(m_uploader->linksAsVariants());
    uploadAndWait();  // it fails again
    QCOMPARE(links(), QList<QJsonArray>{QJsonArray({12, 11})});
    m_server->answerWith(
        "POST", mediaUrl, [](const HttpRequest&) { return fakes::jsonResponse(201, fakes::imageJson(13)); });

    uploadAndWait();

    QCOMPARE(links().size(), 2);
    QCOMPARE(links().last(), QJsonArray({12, 13}));
}

// Also while that one fails again
void TestUploader::linksNewFilesWithThoseOfAFailedFile()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("notes.png")), fileNamed(QStringLiteral("new_12.jpg"))});
    m_uploader->setLinkAsVariants(true);
    uploadAndWait();
    QCOMPARE(links().size(), 0);
    m_uploader->addFiles({fileNamed(QStringLiteral("new_11.jpg"))});

    uploadAndWait();

    QCOMPARE(links(), QList<QJsonArray>{QJsonArray({12, 11})});
}

void TestUploader::linksWhatIsSentAfterACancel()
{
    m_uploader->addFiles({fileNamed(QStringLiteral("new_11.jpg")), fileNamed(QStringLiteral("new_12.jpg"))});
    m_uploader->setLinkAsVariants(true);
    QSignalSpy finished(m_uploader.get(), &Uploader::finished);
    m_uploader->start();
    m_uploader->cancel();
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(m_uploader->count(), 1);
    QCOMPARE(links().size(), 0);

    uploadAndWait();

    QCOMPARE(links(), QList<QJsonArray>{QJsonArray({11, 12})});
}

void TestUploader::tellsWhyTheFilesAreNotLinked()
{
    m_server->answer("POST", variantsUrl, fakes::problem(404, "not_found"));
    m_uploader->addFiles({fileNamed(QStringLiteral("new_11.jpg")), fileNamed(QStringLiteral("new_12.jpg"))});
    m_uploader->setLinkAsVariants(true);

    uploadAndWait();

    QVERIFY(!m_uploader->outcomeLinkProblem().isEmpty());
    QCOMPARE(m_uploader->outcomeUploaded(), 2);
    QCOMPARE(m_uploader->count(), 0);
    m_uploader->dismissOutcome();
    QCOMPARE(m_uploader->outcomeLinkProblem(), QString());
}

}  // namespace photobook::uploader

QTEST_GUILESS_MAIN(photobook::uploader::TestUploader)

#include "TestUploader.moc"
