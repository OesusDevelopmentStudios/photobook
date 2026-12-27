/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <stop_token>
#include <utility>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

#include "ErrorMessages.hpp"
#include "HttpTransport.hpp"
#include "ServerClient.hpp"
#include "ServerClientFactory.hpp"
#include "fakes/MediaJson.hpp"
#include "fakes/WebServer.hpp"

namespace photobook::server_client
{

namespace
{

// Records the requests and answers each with the response set before; no network involved. A download's file is
// created as the real transport does, and gets the body only of a successful answer.
class FakeTransport : public HttpTransport
{
public:
    QFuture<HttpResponse> send(const HttpRequest& request) override
    {
        requests.append(request);
        if (!request.sink.has_value())
        {
            return QtFuture::makeReadyValueFuture(nextResponse);
        }

        HttpResponse response = nextResponse;
        QFile file(request.sink->filePath);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            HttpResponse notSent;
            notSent.fileError = file.errorString();
            return QtFuture::makeReadyValueFuture(notSent);
        }

        if (response.status >= 200 && response.status < 300)
        {
            file.write(std::exchange(response.body, {}));
            if (request.sink->onProgress)
            {
                request.sink->onProgress(file.size(), file.size());
            }
        }

        return QtFuture::makeReadyValueFuture(response);
    }

    HttpRequest lastRequest() const
    {
        return requests.last();
    }

    HttpResponse nextResponse;
    QList<HttpRequest> requests;
};

HttpResponse answer(int status, const QByteArray& body = {})
{
    HttpResponse response;
    response.status = status;
    response.body = body;
    return response;
}

QByteArray headerOf(const HttpRequest& request, const QByteArray& name)
{
    for (const auto& [headerName, value] : request.headers)
    {
        if (headerName == name)
        {
            return value;
        }
    }

    return {};
}

QJsonObject jsonBodyOf(const HttpRequest& request)
{
    return QJsonDocument::fromJson(request.body).object();
}

const QByteArray beachSha256(64, 'a');

QByteArray beachImageJson()
{
    return R"({"id":5,"sha256":)" + ('"' + beachSha256 + '"') + R"(,"original_filename":"beach.jpg",
        "storage_path":"photo/sample_artist/2025/beach_aaaaaaaa.jpg","mime_type":"image/jpeg","width":4000,
        "height":3000,"file_size":5000000000,"taken_at":"2025-07-14T18:03:12","taken_at_source":"exif",
        "camera_make":"Canon","camera_model":"Canon EOS 6D","software":null,
        "imported_at":"2026-11-15T19:22:03.724229Z","updated_at":"2026-11-15T19:22:04Z",
        "tags":["category:photo","general:summer"],"auto_tags":[],"revision":0,"variant_count":0,"links":{"self":"/api/v1/media/5",
        "file":"/api/v1/media/5/file","thumbnail":"/api/v1/media/5/thumbnail"},"media_kind":"image"})";
}

// As the server sends it once the file changed
QByteArray withRevision(const QByteArray& imageJson, int revision)
{
    QJsonObject image = QJsonDocument::fromJson(imageJson).object();
    image.insert(QStringLiteral("revision"), revision);
    QJsonObject links = image.value(QStringLiteral("links")).toObject();
    for (const QString& link : {QStringLiteral("file"), QStringLiteral("thumbnail")})
    {
        links.insert(link, QString(links.value(link).toString() + QStringLiteral("?rev=%1").arg(revision)));
    }

    image.insert(QStringLiteral("links"), links);
    return QJsonDocument(image).toJson(QJsonDocument::Compact);
}

// A query parameter as the server reads it, which turns "+" into a space
QString serverSideValue(const QUrl& url, const QByteArray& key)
{
    for (const QByteArray& pair : url.query(QUrl::FullyEncoded).toUtf8().split('&'))
    {
        const qsizetype separator = pair.indexOf('=');
        if (pair.left(separator) == key)
        {
            QByteArray value = pair.mid(separator + 1);
            value.replace('+', ' ');
            return QString::fromUtf8(QByteArray::fromPercentEncoding(value));
        }
    }

    return {};
}

Media videoNamed(const QString& originalFilename)
{
    Media media;
    media.id = 5;
    media.originalFilename = originalFilename;
    media.storagePath = QStringLiteral("video/2026/walk_aaaaaaaa.mp4");
    media.mediaKind = MediaKind::Video;
    return media;
}

// Everything in the folder, also what a download left behind
QStringList filesIn(const QTemporaryDir& folder)
{
    return QDir(folder.path()).entryList(QDir::Files | QDir::Hidden, QDir::Name);
}

// Answers the first request it gets with these bytes, then closes the connection or keeps it open.
void answerOnce(QTcpServer& server, const QByteArray& bytes, bool close)
{
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server, bytes, close]() {
        QTcpSocket* socket = server.nextPendingConnection();
        QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket, bytes, close]() {
            socket->readAll();
            socket->write(bytes);
            if (close)
            {
                socket->disconnectFromHost();
            }
        });
    });
}

QByteArray fileAnswerHeader(qint64 contentLength)
{
    return "HTTP/1.1 200 OK\r\nContent-Type: video/mp4\r\nContent-Length: " + QByteArray::number(contentLength) +
           "\r\n\r\n";
}

QString writeFile(const QTemporaryDir& folder, const QString& name, const QByteArray& content)
{
    const QString path = folder.filePath(name);
    QFile file(path);
    if (file.open(QIODevice::WriteOnly))
    {
        file.write(content);
    }

    return path;
}

// The future's value; the fake transport answers at once, so it is ready.
template <typename T> T valueOf(const QFuture<T>& future)
{
    Q_ASSERT(future.isFinished());
    return future.result();
}

}  // namespace

class TestServerClient : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void buildsUrlsUnderTheServerUrl_data();
    void buildsUrlsUnderTheServerUrl();
    void sendsTheTokenOnceItIsSet();

    void readsTheServerInfo();
    void readsTheInfoOfAServerOlderThan020();
    void readsTheServersUpdate();
    void takesAnUnreadableUpdateForNone_data();
    void takesAnUnreadableUpdateForNone();
    void asksWhereTheLibraryIsOnThisComputer();
    void logsInAndReadsTheToken();
    void readsTheCurrentUser();
    void logsInWithARoleItDoesNotKnow();
    void readsTheDevices();
    void revokesADevice();

    void turnsProblemDetailsIntoErrors();
    void keepsExtraFields();
    void reportsNetworkErrors();
    void describesErrors_data();
    void describesErrors();
    void reportsAnswersWithoutProblemDetails();
    void reportsAnswersThatAreNotJson();
    void namesTheFieldThatIsMissing();
    void readsAMomentAsUtc();
    void refusesATimeItCannotRead_data();
    void refusesATimeItCannotRead();

    void searchesWithEveryParameter();
    void readsAPageOfMedia();
    void hasNoCursorOnTheLastPage();
    void searchesAnAlbumInItsOrder();
    void readsOneItem();
    void readsTheAutomaticTags_data();
    void readsTheAutomaticTags();
    void refusesAutomaticTagsThatAreNoList();
    void readsAVideo();
    void refusesAnUnknownKind();
    void uploadsAFileWithItsMetadata();
    void refusesToUploadAFileItCannotRead();
    void tellsHowMuchOfAnUploadIsSent();
    void keepsTheDuplicateImageInTheError();
    void changesTheTagsOfMedia();
    void downloadsTheFile();
    void deletesMedia();
    void reportsADeletionWithoutThePermission();
    void readsAndChangesVariants();
    void movesWithinAnAlbum();
    void readsAnAlbumWithoutMedia();
    void changesOnlyWhatIsGivenOfAnAlbum();
    void changesManyAlbumsAtOnce();
    void reportsAnAlbumTagThatIsTaken();
    void createsAnEmptyAlbum();
    void asksForTheAlbumsOwnTags();
    void downloadsAFileUnderItsName();
    void numbersANameThatIsTaken();
    void keepsADownloadInsideTheFolder();
    void leavesNothingAfterAnErrorAnswer();
    void reportsAFolderItCannotWriteTo();
    void rotatesAnImage();
    void asksWhetherAnImageCanBeRotated();
    void givesAChangedFileANewAddress();

    void suggestsTags();
    void countsTheMediaOfAnItemsTags();
    void readsTheAlbums();
    void searchesAndSortsTheAlbums();
    void asksForAStreamUrl();
    void keepsTheServersPathInAStreamUrl();
    void readsAStoryboard();
    void refusesAStoryboardWithoutFrames();
    void namesTheFieldOfACoverThatIsMissing();
    void readsTheNamespaces();
    void namesTheItemThatIsWrong();

    void realTransportReadsAnAnswer();
    void realTransportReportsARefusedConnection();
    void realTransportUploadsTheFileAsMultipart();
    void realTransportDownloadsIntoTheFile();
    void realTransportLeavesNothingWhenADownloadBreaksOff();
    void realTransportStopsADownloadAtOnce();
    void aRequestOutlivesItsClient();

private:
    std::shared_ptr<FakeTransport> m_transport;
    std::unique_ptr<ServerClient> m_client;
};

void TestServerClient::init()
{
    m_transport = std::make_shared<FakeTransport>();
    m_client = std::make_unique<ServerClient>(QUrl(QStringLiteral("http://raspberrypi.local:8737")), m_transport);
}

void TestServerClient::buildsUrlsUnderTheServerUrl_data()
{
    QTest::addColumn<QString>("serverUrl");
    QTest::addColumn<QString>("expectedUrl");

    QTest::newRow("host and port") << "http://raspberrypi.local:8737"
                                   << "http://raspberrypi.local:8737/api/v1/server/info";
    QTest::newRow("trailing slash") << "https://photos.example.org/"
                                    << "https://photos.example.org/api/v1/server/info";
    QTest::newRow("behind a proxy path") << "https://example.org/photobook/"
                                         << "https://example.org/photobook/api/v1/server/info";
}

void TestServerClient::buildsUrlsUnderTheServerUrl()
{
    QFETCH(QString, serverUrl);
    QFETCH(QString, expectedUrl);
    const auto client = std::make_unique<ServerClient>(QUrl(serverUrl), m_transport);
    m_transport->nextResponse = answer(200, R"({"name":"photobook-db","version":"0.1.0","api_version":1,
                                                "setup_required":false})");

    QVERIFY(valueOf(client->serverInfo()).has_value());

    QCOMPARE(m_transport->lastRequest().url.toString(), expectedUrl);
}

void TestServerClient::sendsTheTokenOnceItIsSet()
{
    m_transport->nextResponse = answer(204);

    QVERIFY(valueOf(m_client->revokeDevice(1)).has_value());
    m_client->setToken(QStringLiteral("pk_secret"));
    QVERIFY(valueOf(m_client->revokeDevice(1)).has_value());

    QCOMPARE(headerOf(m_transport->requests.at(0), "Authorization"), QByteArray());
    QCOMPARE(headerOf(m_transport->requests.at(1), "Authorization"), QByteArray("Bearer pk_secret"));
}

void TestServerClient::readsTheServerInfo()
{
    m_transport->nextResponse = answer(200, R"({"name":"photobook-db","version":"0.2.0","api_version":1,
                                                "setup_required":true,"video_support":true})");

    const Result<ServerInfo> info = valueOf(m_client->serverInfo());

    QVERIFY(info.has_value());
    QCOMPARE(m_transport->lastRequest().method, QByteArray("GET"));
    QCOMPARE(info->name, QStringLiteral("photobook-db"));
    QCOMPARE(info->version, QStringLiteral("0.2.0"));
    QCOMPARE(info->apiVersion, 1);
    QVERIFY(info->setupRequired);
    QVERIFY(info->videoSupport);
    QVERIFY(!info->update.has_value());  // a 0.2 server does not say
}

// It does not say whether it takes videos; the app reads its version to tell the user it is too old.
void TestServerClient::readsTheInfoOfAServerOlderThan020()
{
    m_transport->nextResponse = answer(200, R"({"name":"photobook-db","version":"0.1.0","api_version":1,
                                                "setup_required":false})");

    const Result<ServerInfo> info = valueOf(m_client->serverInfo());

    QVERIFY(info.has_value());
    QCOMPARE(info->version, QStringLiteral("0.1.0"));
    QVERIFY(!info->videoSupport);
}

void TestServerClient::readsTheServersUpdate()
{
    m_transport->nextResponse = answer(200, R"({"name":"photobook-db","version":"0.3.0","api_version":1,
        "setup_required":false,"video_support":true,
        "update":{"version":"0.4.0","same_line":false,"url":"https://github.com/example/releases/tag/v0.4.0"}})");

    const Result<ServerInfo> info = valueOf(m_client->serverInfo());

    QVERIFY(info.has_value() && info->update.has_value());
    QCOMPARE(info->update->version, QStringLiteral("0.4.0"));
    QVERIFY(!info->update->sameLine);
    QCOMPARE(info->update->releaseUrl, QUrl(QStringLiteral("https://github.com/example/releases/tag/v0.4.0")));
}

// The update only shows a notice: a strange one is no reason to refuse the server.
void TestServerClient::takesAnUnreadableUpdateForNone_data()
{
    QTest::addColumn<QByteArray>("update");

    QTest::newRow("null") << QByteArray("null");
    QTest::newRow("no version") << QByteArray(R"({"same_line":true,"url":"https://github.com/x"})");
    QTest::newRow("no link") << QByteArray(R"({"version":"0.3.1","same_line":true})");
    QTest::newRow("a relative link") << QByteArray(R"({"version":"0.3.1","same_line":true,"url":"releases/x"})");
    QTest::newRow("not an object") << QByteArray(R"("0.3.1")");
}

void TestServerClient::takesAnUnreadableUpdateForNone()
{
    QFETCH(QByteArray, update);
    const QByteArray info =
        R"({"name":"photobook-db","version":"0.3.0","api_version":1,"setup_required":false,"video_support":true,)";
    m_transport->nextResponse = answer(200, info + R"("update":)" + update + "}");

    const Result<ServerInfo> read = valueOf(m_client->serverInfo());

    QVERIFY(read.has_value());
    QVERIFY(!read->update.has_value());
}

void TestServerClient::asksWhereTheLibraryIsOnThisComputer()
{
    m_transport->nextResponse = answer(200, R"({"library_dir":"/home/restrictedUser/Pictures/photobook-library"})");

    const Result<LocalLibrary> library = valueOf(m_client->localLibrary(QStringLiteral("9d623a36")));

    const QUrl url = m_transport->lastRequest().url;
    QCOMPARE(url.path(), QStringLiteral("/api/v1/server/local"));
    QCOMPARE(serverSideValue(url, "machine"), QStringLiteral("9d623a36"));
    QVERIFY(library.has_value());
    QCOMPARE(library->libraryDir, QStringLiteral("/home/restrictedUser/Pictures/photobook-library"));
}

void TestServerClient::logsInAndReadsTheToken()
{
    m_transport->nextResponse = answer(201, R"({"id":3,"token":"pk_new", "user":{"id":2,"username":"restrictedUser",
                                                "role":"user","may_delete_media":true}})");

    const Result<Login> login = valueOf(
        m_client->logIn(QStringLiteral("restrictedUser"), QStringLiteral("correct horse"), QStringLiteral("laptop")));

    const HttpRequest request = m_transport->lastRequest();
    QCOMPARE(request.method, QByteArray("POST"));
    QCOMPARE(request.url.path(), QStringLiteral("/api/v1/auth/tokens"));
    QCOMPARE(headerOf(request, "Content-Type"), QByteArray("application/json"));
    QCOMPARE(jsonBodyOf(request),
             QJsonObject({{QStringLiteral("username"), QStringLiteral("restrictedUser")},
                          {QStringLiteral("password"), QStringLiteral("correct horse")},
                          {QStringLiteral("device_name"), QStringLiteral("laptop")}}));
    QVERIFY(login.has_value());
    QCOMPARE(login->token, QStringLiteral("pk_new"));
    QCOMPARE(login->user.username, QStringLiteral("restrictedUser"));
    QVERIFY(login->user.mayDeleteMedia);
}

void TestServerClient::readsTheCurrentUser()
{
    m_transport->nextResponse =
        answer(200, R"({"id":1,"username":"normalUser","role":"admin","may_delete_media":false})");

    const Result<UserSummary> currentUser = valueOf(m_client->currentUser());

    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/auth/me"));
    QVERIFY(currentUser.has_value());
    QCOMPARE(currentUser->username, QStringLiteral("normalUser"));
    QVERIFY(!currentUser->mayDeleteMedia);
}

// A newer server may have more roles; the app has no use for the role.
void TestServerClient::logsInWithARoleItDoesNotKnow()
{
    m_transport->nextResponse = answer(201, R"({"id":3,"token":"pk_new", "user":{"id":2,"username":"restrictedUser",
                                                "role":"moderator","may_delete_media":false}})");

    const Result<Login> login = valueOf(
        m_client->logIn(QStringLiteral("restrictedUser"), QStringLiteral("correct horse"), QStringLiteral("laptop")));

    QVERIFY(login.has_value());
    QCOMPARE(login->user.username, QStringLiteral("restrictedUser"));
}

void TestServerClient::readsTheDevices()
{
    m_transport->nextResponse = answer(200, R"({"items":[
        {"id":1,"device_name":"laptop","created_at":"2026-11-15T19:22:03.724229Z",
         "last_used_at":"2026-11-15T19:22:04Z","expires_at":null,"is_current":true},
        {"id":2,"device_name":"Web admin","created_at":"2026-11-15T08:00:00Z",
         "last_used_at":"2026-11-15T09:00:00Z","expires_at":"2026-11-15T20:00:00Z","is_current":false}]})");

    const Result<QList<DeviceToken>> devices = valueOf(m_client->devices());

    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/auth/tokens"));
    QVERIFY(devices.has_value());
    QCOMPARE(devices->size(), 2);
    const DeviceToken laptop = devices->at(0);
    QCOMPARE(laptop.deviceName, QStringLiteral("laptop"));
    QVERIFY(laptop.isCurrent);
    QVERIFY(!devices->at(1).isCurrent);
}

void TestServerClient::revokesADevice()
{
    m_transport->nextResponse = answer(204);

    const Result<void> revoked = valueOf(m_client->revokeDevice(7));

    QCOMPARE(m_transport->lastRequest().method, QByteArray("DELETE"));
    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/auth/tokens/7"));
    QVERIFY(revoked.has_value());
}

void TestServerClient::turnsProblemDetailsIntoErrors()
{
    m_transport->nextResponse = answer(404, R"({"type":"https://photobook.invalid/problems/not-found",
        "title":"Image not found","status":404,"code":"not_found","detail":"One of the images does not exist."})");

    const Result<Media> result = valueOf(m_client->media(7));

    QVERIFY(!result.has_value());
    QCOMPARE(result.error().httpStatus, 404);
    QCOMPARE(result.error().code, QStringLiteral("not_found"));
    QCOMPARE(result.error().title, QStringLiteral("Image not found"));
    QCOMPARE(result.error().detail, QStringLiteral("One of the images does not exist."));
}

void TestServerClient::keepsExtraFields()
{
    m_transport->nextResponse = answer(422, R"({"type":"t","title":"Invalid request","status":422,
        "code":"validation_error","errors":[{"field":"query.limit","message":"1 to 500"}],"tag":"a|b"})");

    const Result<MediaPage> result = valueOf(m_client->searchMedia(MediaQuery{}));

    QVERIFY(!result.has_value());
    QCOMPARE(result.error().code, QStringLiteral("validation_error"));
    QCOMPARE(result.error().problem.value(QStringLiteral("tag")).toString(), QStringLiteral("a|b"));
}

void TestServerClient::reportsNetworkErrors()
{
    m_transport->nextResponse.networkError = QStringLiteral("Connection refused");

    const Result<ServerInfo> result = valueOf(m_client->serverInfo());

    QVERIFY(!result.has_value());
    QCOMPARE(result.error().code, networkErrorCode);
    QCOMPARE(result.error().httpStatus, 0);
    QCOMPARE(result.error().detail, QStringLiteral("Connection refused"));
}

void TestServerClient::describesErrors_data()
{
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("detail");
    QTest::addColumn<QString>("message");

    QTest::newRow("a title and its explanation") << QStringLiteral("not_found") << QStringLiteral("It was deleted.")
                                                 << QStringLiteral("Media not found. It was deleted.");
    QTest::newRow("a title alone") << QStringLiteral("not_found") << QString() << QStringLiteral("Media not found");
    QTest::newRow("no answer") << networkErrorCode << QStringLiteral("Connection refused")
                               << QStringLiteral("The server does not answer: Connection refused");
}

void TestServerClient::describesErrors()
{
    QFETCH(const QString, code);
    QFETCH(const QString, detail);
    ApiError error;
    error.code = code;
    error.title = QStringLiteral("Media not found");
    error.detail = detail;

    QTEST(describeError(error), "message");
}

void TestServerClient::reportsAnswersWithoutProblemDetails()
{
    m_transport->nextResponse = answer(502, "<html>Bad Gateway</html>");  // e.g. from a reverse proxy

    const Result<ServerInfo> result = valueOf(m_client->serverInfo());

    QVERIFY(!result.has_value());
    QCOMPARE(result.error().code, QStringLiteral("http_502"));
    QCOMPARE(result.error().httpStatus, 502);
}

void TestServerClient::reportsAnswersThatAreNotJson()
{
    m_transport->nextResponse = answer(200, "<html>a captive portal</html>");

    const Result<ServerInfo> result = valueOf(m_client->serverInfo());

    QVERIFY(!result.has_value());
    QCOMPARE(result.error().code, invalidResponseCode);
}

void TestServerClient::readsAMomentAsUtc()
{
    QJsonObject image = QJsonDocument::fromJson(beachImageJson()).object();
    image.insert(QStringLiteral("imported_at"), QStringLiteral("2026-11-15T20:22:03+01:00"));
    m_transport->nextResponse = answer(200, QJsonDocument(image).toJson());

    const Result<Media> result = valueOf(m_client->media(5));

    QVERIFY(result.has_value());
    QCOMPARE(result->importedAt.toString(Qt::ISODate), QStringLiteral("2026-11-15T19:22:03Z"));
}

void TestServerClient::refusesATimeItCannotRead_data()
{
    QTest::addColumn<QString>("key");

    QTest::newRow("clock time") << QStringLiteral("taken_at");
    QTest::newRow("UTC") << QStringLiteral("imported_at");
}

void TestServerClient::refusesATimeItCannotRead()
{
    QFETCH(const QString, key);
    QJsonObject image = QJsonDocument::fromJson(beachImageJson()).object();
    image.insert(key, QStringLiteral("yesterday"));
    m_transport->nextResponse = answer(200, QJsonDocument(image).toJson());

    const Result<Media> result = valueOf(m_client->media(5));

    QVERIFY(!result.has_value());
    QCOMPARE(result.error().detail, key + QStringLiteral(": not a date and time: yesterday"));
}

void TestServerClient::namesTheFieldThatIsMissing()
{
    m_transport->nextResponse = answer(201, R"({"id":3,"token":"pk_new","user":{"id":2,"username":"restrictedUser"}})");

    const Result<Login> result = valueOf(
        m_client->logIn(QStringLiteral("restrictedUser"), QStringLiteral("correct horse"), QStringLiteral("laptop")));

    QVERIFY(!result.has_value());
    QCOMPARE(result.error().code, invalidResponseCode);
    QCOMPARE(result.error().detail, QStringLiteral("user.may_delete_media: missing"));
}

void TestServerClient::searchesWithEveryParameter()
{
    m_transport->nextResponse = answer(200, R"({"items":[],"next_cursor":null,"total":0})");
    MediaQuery query;
    query.text = QStringLiteral("category:photo c++ q&a?#1");  // + & ? # are all allowed in tag names
    query.album = QStringLiteral("c++_trip");
    query.sortBy = SortBy::Random;
    query.order = SortOrder::Ascending;
    query.seed = 7;
    query.variantsOf = 12;
    query.limit = 50;
    query.cursor = QStringLiteral("eyJ0IjoiMjAyNSJ9+x");

    QVERIFY(valueOf(m_client->searchMedia(query)).has_value());

    const QUrl url = m_transport->lastRequest().url;
    QCOMPARE(url.path(), QStringLiteral("/api/v1/media"));
    QVERIFY(!QUrlQuery(url).hasQueryItem(QStringLiteral("media_kind")));  // photos and videos
    QCOMPARE(serverSideValue(url, "q"), QStringLiteral("category:photo c++ q&a?#1"));
    QCOMPARE(serverSideValue(url, "album"), QStringLiteral("c++_trip"));
    QCOMPARE(serverSideValue(url, "sort"), QStringLiteral("random"));
    QCOMPARE(serverSideValue(url, "order"), QStringLiteral("asc"));
    QCOMPARE(serverSideValue(url, "seed"), QStringLiteral("7"));
    QCOMPARE(serverSideValue(url, "variants_of"), QStringLiteral("12"));
    QCOMPARE(serverSideValue(url, "limit"), QStringLiteral("50"));
    QCOMPARE(serverSideValue(url, "cursor"), QStringLiteral("eyJ0IjoiMjAyNSJ9+x"));
}

void TestServerClient::readsAPageOfMedia()
{
    m_transport->nextResponse = answer(200, R"({"items":[)" + beachImageJson() + R"(],
        "next_cursor":"eyJ0IjoiMjAyNSJ9","total":11230})");

    const Result<MediaPage> page = valueOf(m_client->searchMedia(MediaQuery()));

    QVERIFY(page.has_value());
    QCOMPARE(page->nextCursor, QStringLiteral("eyJ0IjoiMjAyNSJ9"));
    QCOMPARE(page->total, 11230);
    QCOMPARE(page->items.size(), 1);
    const Media beach = page->items.at(0);
    QCOMPARE(beach.id, 5);
    QCOMPARE(beach.sha256, QString::fromLatin1(beachSha256));
    QCOMPARE(beach.originalFilename, QStringLiteral("beach.jpg"));
    QCOMPARE(beach.storagePath, QStringLiteral("photo/sample_artist/2025/beach_aaaaaaaa.jpg"));
    QCOMPARE(beach.mimeType, QStringLiteral("image/jpeg"));
    QCOMPARE(beach.width, 4000);
    QCOMPARE(beach.height, 3000);
    QCOMPARE(beach.fileSize, Q_INT64_C(5000000000));  // larger than an int
    QCOMPARE(beach.takenAt.date(), QDate(2025, 7, 14));
    QCOMPARE(beach.takenAt.time(), QTime(18, 3, 12));  // the clock time as given, not converted
    QVERIFY(beach.takenAtSource == TakenAtSource::Exif);
    QCOMPARE(beach.cameraMake, QStringLiteral("Canon"));
    QCOMPARE(beach.cameraModel, QStringLiteral("Canon EOS 6D"));
    QCOMPARE(beach.software, QString());
    QCOMPARE(beach.importedAt, QDateTime(QDate(2026, 11, 15), QTime(19, 22, 3, 724), QTimeZone::UTC));
    QCOMPARE(beach.tags, QStringList({QStringLiteral("category:photo"), QStringLiteral("general:summer")}));
    QCOMPARE(beach.fileLink, QUrl(QStringLiteral("/api/v1/media/5/file")));
    QCOMPARE(beach.thumbnailLink, QUrl(QStringLiteral("/api/v1/media/5/thumbnail")));
}

void TestServerClient::hasNoCursorOnTheLastPage()
{
    m_transport->nextResponse = answer(200, R"({"items":[],"next_cursor":null,"total":null})");

    const Result<MediaPage> page = valueOf(m_client->searchMedia(MediaQuery()));

    QVERIFY(page.has_value());
    QVERIFY(page->nextCursor.isEmpty());
    QCOMPARE(page->total, std::nullopt);  // a later page
    QVERIFY(!m_transport->lastRequest().url.query().contains(QStringLiteral("cursor")));
    QVERIFY(!m_transport->lastRequest().url.query().contains(QStringLiteral("album")));
}

void TestServerClient::searchesAnAlbumInItsOrder()
{
    m_transport->nextResponse = answer(200, R"({"items":[],"next_cursor":null,"total":0})");
    MediaQuery query;
    query.album = QStringLiteral("vacation_2015");
    query.sortBy = SortBy::Album;

    QVERIFY(valueOf(m_client->searchMedia(query)).has_value());

    const QUrl url = m_transport->lastRequest().url;
    QCOMPARE(serverSideValue(url, "album"), QStringLiteral("vacation_2015"));
    QCOMPARE(serverSideValue(url, "sort"), QStringLiteral("album"));
}

void TestServerClient::readsOneItem()
{
    m_transport->nextResponse = answer(200, beachImageJson());

    const Result<Media> image = valueOf(m_client->media(5));

    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/media/5"));
    QVERIFY(image.has_value());
    QCOMPARE(image->originalFilename, QStringLiteral("beach.jpg"));
    QCOMPARE(image->mediaKind, MediaKind::Image);
    QCOMPARE(image->durationMs, 0);
}

void TestServerClient::readsTheAutomaticTags_data()
{
    QTest::addColumn<QJsonValue>("autoTags");
    QTest::addColumn<QStringList>("expected");

    QTest::newRow("some") << QJsonValue(QJsonArray{QStringLiteral("general:summer")})
                          << QStringList{QStringLiteral("general:summer")};
    QTest::newRow("none") << QJsonValue(QJsonArray{}) << QStringList{};
}

void TestServerClient::readsTheAutomaticTags()
{
    QFETCH(QJsonValue, autoTags);
    QFETCH(QStringList, expected);
    QJsonObject image = QJsonDocument::fromJson(beachImageJson()).object();
    image.insert(QStringLiteral("auto_tags"), autoTags);
    m_transport->nextResponse = answer(200, QJsonDocument(image).toJson(QJsonDocument::Compact));

    const Result<Media> read = valueOf(m_client->media(5));

    QVERIFY(read.has_value());
    QCOMPARE(read->autoTags, expected);
}

void TestServerClient::refusesAutomaticTagsThatAreNoList()
{
    QJsonObject image = QJsonDocument::fromJson(beachImageJson()).object();
    image.insert(QStringLiteral("auto_tags"), QStringLiteral("general:summer"));
    m_transport->nextResponse = answer(200, QJsonDocument(image).toJson(QJsonDocument::Compact));

    const Result<Media> read = valueOf(m_client->media(5));

    QVERIFY(!read.has_value());
    QCOMPARE(read.error().code, invalidResponseCode);
    QVERIFY2(read.error().detail.startsWith(QStringLiteral("auto_tags: ")), qPrintable(read.error().detail));
}

// As the server sends a video: its kind, its length and its own recording time, and its codecs
QByteArray wavesVideoJson()
{
    QJsonObject video = QJsonDocument::fromJson(beachImageJson()).object();
    video.insert(QStringLiteral("original_filename"), QStringLiteral("waves.mp4"));
    video.insert(QStringLiteral("mime_type"), QStringLiteral("video/mp4"));
    video.insert(QStringLiteral("taken_at_source"), QStringLiteral("container"));
    video.insert(QStringLiteral("media_kind"), QStringLiteral("video"));
    video.insert(QStringLiteral("video"),
                 QJsonObject{{QStringLiteral("duration_ms"), 222400},
                             {QStringLiteral("video_codec"), QStringLiteral("h264")},
                             {QStringLiteral("audio_codec"), QJsonValue(QJsonValue::Null)},
                             {QStringLiteral("bitrate"), 8120000},
                             {QStringLiteral("frame_rate"), 29.97}});
    return QJsonDocument(video).toJson(QJsonDocument::Compact);
}

void TestServerClient::readsAVideo()
{
    m_transport->nextResponse = answer(200, wavesVideoJson());

    const Result<Media> video = valueOf(m_client->media(5));

    QVERIFY2(video.has_value(), qPrintable(video.has_value() ? QString() : video.error().detail));
    QCOMPARE(video->mediaKind, MediaKind::Video);
    QCOMPARE(video->durationMs, 222400);
    QCOMPARE(video->takenAtSource, TakenAtSource::Container);
}

void TestServerClient::refusesAnUnknownKind()
{
    QJsonObject sound = QJsonDocument::fromJson(beachImageJson()).object();
    sound.insert(QStringLiteral("media_kind"), QStringLiteral("sound"));
    m_transport->nextResponse = answer(200, QJsonDocument(sound).toJson(QJsonDocument::Compact));

    const Result<Media> image = valueOf(m_client->media(5));

    QVERIFY(!image.has_value());
    QCOMPARE(image.error().detail, QStringLiteral("media_kind: unknown kind sound"));
}

void TestServerClient::uploadsAFileWithItsMetadata()
{
    QTemporaryDir folder;
    m_transport->nextResponse = answer(201, beachImageJson());
    MediaUpload upload;
    upload.filePath = writeFile(folder, QStringLiteral("beach.jpg"), "fake jpeg bytes");
    upload.originalFilename = QStringLiteral("beach.jpg");
    upload.fileModified = QDateTime(QDate(2025, 7, 14), QTime(18, 3, 12));  // local time on this computer
    upload.sha256 = QString::fromLatin1(beachSha256);
    upload.tags = {QStringLiteral("category:photo"), QStringLiteral("summer")};

    const Result<Media> image = valueOf(m_client->uploadMedia(upload));

    const HttpRequest request = m_transport->lastRequest();
    QCOMPARE(request.method, QByteArray("POST"));
    QCOMPARE(request.url.path(), QStringLiteral("/api/v1/media"));
    QVERIFY(request.form.has_value());
    QCOMPARE(request.form->fileField, QByteArray("file"));
    QCOMPARE(request.form->filePath, upload.filePath);
    QCOMPARE(request.form->fileName, QStringLiteral("beach.jpg"));
    QCOMPARE(request.form->fields.size(), 1);
    QCOMPARE(request.form->fields.at(0).first, QByteArray("metadata"));
    const QJsonArray tags({QStringLiteral("category:photo"), QStringLiteral("summer")});
    QCOMPARE(QJsonDocument::fromJson(request.form->fields.at(0).second).object(),
             QJsonObject({{QStringLiteral("original_filename"), QStringLiteral("beach.jpg")},
                          {QStringLiteral("tags"), tags},
                          {QStringLiteral("client_sha256"), QString::fromLatin1(beachSha256)},
                          {QStringLiteral("file_mtime"), QStringLiteral("2025-07-14T18:03:12")}}));
    QVERIFY(image.has_value());
}

void TestServerClient::refusesToUploadAFileItCannotRead()
{
    MediaUpload upload;
    upload.filePath = QStringLiteral("/nowhere/beach.jpg");
    upload.originalFilename = QStringLiteral("beach.jpg");

    const Result<Media> result = valueOf(m_client->uploadMedia(upload));

    QVERIFY(!result.has_value());
    QCOMPARE(result.error().code, fileUnreadableCode);
    QVERIFY(m_transport->requests.isEmpty());
}

// As a share of the request, which is the file and a little more; nothing while its size is not known yet.
void TestServerClient::tellsHowMuchOfAnUploadIsSent()
{
    QTemporaryDir folder;
    m_transport->nextResponse = answer(201, beachImageJson());
    MediaUpload upload;
    upload.filePath = writeFile(folder, QStringLiteral("beach.jpg"), "fake jpeg bytes");
    upload.originalFilename = QStringLiteral("beach.jpg");
    QList<double> shares;
    upload.onProgress = [&shares](double share) { shares.append(share); };

    QVERIFY(valueOf(m_client->uploadMedia(upload)).has_value());
    const MultipartForm form = *m_transport->lastRequest().form;
    form.onProgress(0, 0);
    form.onProgress(50, 200);
    form.onProgress(200, 200);

    QCOMPARE(shares, QList<double>({0.25, 1.0}));
}

void TestServerClient::keepsTheDuplicateImageInTheError()
{
    QTemporaryDir folder;
    m_transport->nextResponse =
        answer(409,
               R"({"type":"t","title":"Already in the library","status":409,"code":"duplicate_media",
                        "existing_media_id":5,"sha256":)" +
                   ('"' + beachSha256 + '"') + "}");
    MediaUpload upload;
    upload.filePath = writeFile(folder, QStringLiteral("beach.jpg"), "fake jpeg bytes");
    upload.originalFilename = QStringLiteral("beach.jpg");

    const Result<Media> result = valueOf(m_client->uploadMedia(upload));

    QVERIFY(!result.has_value());
    QCOMPARE(result.error().code, QStringLiteral("duplicate_media"));
    QCOMPARE(result.error().problem.value(QStringLiteral("sha256")).toString(), QString::fromLatin1(beachSha256));
    QCOMPARE(result.error().problem.value(QStringLiteral("existing_media_id")).toInt(), 5);
}

void TestServerClient::changesTheTagsOfMedia()
{
    m_transport->nextResponse = answer(200, R"({"items":[)" + beachImageJson() + "]}");
    const TagChanges changes{{QStringLiteral("author:sample_artist")}, {QStringLiteral("general:summer")}};

    const Result<QList<Media>> changed = valueOf(m_client->changeMediaTags({5}, changes));

    const HttpRequest request = m_transport->lastRequest();
    QCOMPARE(request.method, QByteArray("POST"));
    QCOMPARE(request.url.path(), QStringLiteral("/api/v1/media/bulk-tags"));
    QCOMPARE(jsonBodyOf(request),
             QJsonObject({{QStringLiteral("media_ids"), QJsonArray({5})},
                          {QStringLiteral("add_tags"), QJsonArray({QStringLiteral("author:sample_artist")})},
                          {QStringLiteral("remove_tags"), QJsonArray({QStringLiteral("general:summer")})}}));
    QCOMPARE(changed.value().size(), 1);
    QCOMPARE(changed->first().id, 5);
}

void TestServerClient::rotatesAnImage()
{
    m_transport->nextResponse = answer(200, withRevision(beachImageJson(), 1));

    const Result<Media> image = valueOf(m_client->rotateImage(5, 90));

    const HttpRequest request = m_transport->lastRequest();
    QCOMPARE(request.method, QByteArray("POST"));
    QCOMPARE(request.url.path(), QStringLiteral("/api/v1/media/5/rotation"));
    QCOMPARE(jsonBodyOf(request), QJsonObject({{QStringLiteral("degrees"), 90}}));
    QVERIFY(image.has_value());
    QCOMPARE(image->revision, 1);
}

void TestServerClient::asksWhetherAnImageCanBeRotated()
{
    m_transport->nextResponse = answer(200, R"({"supported":true})");
    const Result<bool> supported = valueOf(m_client->canRotateImage(5));

    QCOMPARE(m_transport->lastRequest().method, QByteArray("GET"));
    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/media/5/rotation"));
    QCOMPARE(supported.value_or(false), true);

    m_transport->nextResponse = answer(200, R"({"supported":false})");
    QCOMPARE(valueOf(m_client->canRotateImage(5)).value_or(true), false);

    m_transport->nextResponse = answer(405, "{}");  // an older server
    QVERIFY(!valueOf(m_client->canRotateImage(5)).has_value());
}

// The server's links carry the revision, so a changed file has a new address and no cache shows it as it was
void TestServerClient::givesAChangedFileANewAddress()
{
    m_transport->nextResponse = answer(200, withRevision(beachImageJson(), 2));
    const Media image = valueOf(m_client->media(5)).value();

    const QUrl file = m_client->fileUrl(image);
    const QUrl thumbnail = m_client->thumbnailUrl(image.thumbnailLink, ThumbnailSize::Small);

    QCOMPARE(file.toString(QUrl::RemoveQuery), QStringLiteral("http://raspberrypi.local:8737/api/v1/media/5/file"));
    QCOMPARE(serverSideValue(file, "rev"), QStringLiteral("2"));
    QCOMPARE(thumbnail.path(), QStringLiteral("/api/v1/media/5/thumbnail"));
    QCOMPARE(serverSideValue(thumbnail, "rev"), QStringLiteral("2"));
    QCOMPARE(serverSideValue(thumbnail, "size"), QStringLiteral("256"));
}

void TestServerClient::downloadsTheFile()
{
    m_transport->nextResponse = answer(200, "jpeg bytes");
    const Result<QByteArray> file = valueOf(m_client->mediaFile(5));
    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/media/5/file"));
    QCOMPARE(file.value(), QByteArray("jpeg bytes"));

    m_transport->nextResponse =
        answer(404, R"({"type":"t","title":"Image not found","status":404,"code":"not_found"})");
    const Result<QByteArray> missing = valueOf(m_client->mediaFile(99));
    QCOMPARE(missing.error().code, QStringLiteral("not_found"));
}

void TestServerClient::deletesMedia()
{
    m_transport->nextResponse = answer(200, R"({"deleted":2})");

    const Result<int> deleted = valueOf(m_client->deleteMedia({5, 9}));

    QCOMPARE(deleted.value(), 2);
    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/media/bulk-delete"));
    QCOMPARE(jsonBodyOf(m_transport->lastRequest()).value(QStringLiteral("media_ids")).toArray(), QJsonArray({5, 9}));
}

// The app offers Delete only with the permission, but it may have been taken away meanwhile.
void TestServerClient::reportsADeletionWithoutThePermission()
{
    m_transport->nextResponse =
        answer(403, R"({"type":"t","title":"Not allowed to delete","status":403,"code":"delete_not_allowed"})");

    const Result<int> deleted = valueOf(m_client->deleteMedia({5}));

    QVERIFY(!deleted.has_value());
    QCOMPARE(deleted.error().code, QStringLiteral("delete_not_allowed"));
}

void TestServerClient::readsAndChangesVariants()
{
    QJsonObject first = fakes::imageJson(9);
    first.insert(QStringLiteral("variant_count"), 2);
    const QByteArray variants =
        QJsonDocument(QJsonObject{{QStringLiteral("items"), QJsonArray{first, fakes::imageJson(5)}}}).toJson();
    m_transport->nextResponse = answer(200, variants);

    const Result<QList<Media>> read = valueOf(m_client->mediaVariants(5));
    const HttpRequest reading = m_transport->lastRequest();
    const Result<QList<Media>> linked = valueOf(m_client->linkVariants({9, 5}));
    const HttpRequest linking = m_transport->lastRequest();
    const Result<QList<Media>> put = valueOf(m_client->putVariantFirst(9));
    const HttpRequest putting = m_transport->lastRequest();
    m_transport->nextResponse = answer(204);
    const Result<void> unlinked = valueOf(m_client->unlinkVariant(5));
    const HttpRequest unlinking = m_transport->lastRequest();

    for (const Result<QList<Media>>& result : {read, linked, put})
    {
        QCOMPARE(result.value().size(), 2);
        QCOMPARE(result->first().id, 9);
        QCOMPARE(result->first().variantCount, 2);
        QCOMPARE(result->last().variantCount, 0);
    }

    QVERIFY(unlinked.has_value());
    QCOMPARE(reading.method, QByteArray("GET"));
    QCOMPARE(reading.url.path(), QStringLiteral("/api/v1/media/5/variants"));
    QCOMPARE(linking.method, QByteArray("POST"));
    QCOMPARE(linking.url.path(), QStringLiteral("/api/v1/media/variants"));
    QCOMPARE(jsonBodyOf(linking).value(QStringLiteral("media_ids")).toArray(), QJsonArray({9, 5}));
    QCOMPARE(putting.method, QByteArray("POST"));
    QCOMPARE(putting.url.path(), QStringLiteral("/api/v1/media/9/variants/first"));
    QCOMPARE(unlinking.method, QByteArray("POST"));
    QCOMPARE(unlinking.url.path(), QStringLiteral("/api/v1/media/5/variants/unlink"));
}

void TestServerClient::movesWithinAnAlbum()
{
    m_transport->nextResponse = answer(204);

    QVERIFY(valueOf(m_client->moveInAlbum(QStringLiteral("trip #2"), {9, 5}, 7)).has_value());
    const HttpRequest before = m_transport->lastRequest();
    QVERIFY(valueOf(m_client->moveInAlbum(QStringLiteral("trip"), {9}, std::nullopt)).has_value());
    const HttpRequest toTheEnd = m_transport->lastRequest();

    QCOMPARE(before.url.path(QUrl::FullyEncoded), QStringLiteral("/api/v1/albums/trip%20%232/order"));
    QCOMPARE(jsonBodyOf(before).value(QStringLiteral("media_ids")).toArray(), QJsonArray({9, 5}));
    QCOMPARE(jsonBodyOf(before).value(QStringLiteral("before_media_id")).toInt(), 7);
    QVERIFY(jsonBodyOf(toTheEnd).value(QStringLiteral("before_media_id")).isNull());
}

// As the server gives one without media: no rating, no cover
const QByteArray emptyAlbum = R"({"tag":"summer_trip","name":"Summer!","rating":null,"rating_is_chosen":false,"tags":[],
    "media_count":0,"cover":null,"taken_from":null,"taken_to":null,"last_changed_at":"2026-11-20T18:03:11Z"})";

void TestServerClient::readsAnAlbumWithoutMedia()
{
    m_transport->nextResponse = answer(200, emptyAlbum);

    const Result<Album> album = valueOf(m_client->album(QStringLiteral("trip #2")));

    QCOMPARE(m_transport->lastRequest().method, QByteArray("GET"));
    QCOMPARE(m_transport->lastRequest().url.path(QUrl::FullyEncoded), QStringLiteral("/api/v1/albums/trip%20%232"));
    QVERIFY(album.has_value());
    QCOMPARE(album->name, QStringLiteral("Summer!"));
    QVERIFY(album->rating.isEmpty() && album->coverThumbnailLink.isEmpty());
}

void TestServerClient::changesOnlyWhatIsGivenOfAnAlbum()
{
    m_transport->nextResponse = answer(200, emptyAlbum);

    const Result<Album> changed =
        valueOf(m_client->changeAlbum(QStringLiteral("trip #2"), {.tag = QStringLiteral("Summer trip")}));
    const HttpRequest request = m_transport->lastRequest();
    (void)valueOf(
        m_client->changeAlbum(QStringLiteral("trip"),
                              {.name = QStringLiteral("Trip!"),
                               .rating = QString(),
                               .tags = {{QStringLiteral("category:comic")}, {QStringLiteral("general:sunny")}}}));
    const QJsonObject others = jsonBodyOf(m_transport->lastRequest());
    (void)valueOf(m_client->changeAlbum(QStringLiteral("trip"), {.rating = QStringLiteral("private")}));

    QCOMPARE(changed.value().tag, QStringLiteral("summer_trip"));
    QCOMPARE(request.method, QByteArray("PATCH"));
    QCOMPARE(request.url.path(QUrl::FullyEncoded), QStringLiteral("/api/v1/albums/trip%20%232"));
    QCOMPARE(jsonBodyOf(request).value(QStringLiteral("tag")).toString(), QStringLiteral("Summer trip"));
    QVERIFY(!jsonBodyOf(request).contains(QStringLiteral("name")));
    QVERIFY(!jsonBodyOf(request).contains(QStringLiteral("rating")));  // null would take a chosen one off
    QVERIFY(!others.contains(QStringLiteral("tag")));
    QCOMPARE(others.value(QStringLiteral("name")).toString(), QStringLiteral("Trip!"));
    QVERIFY(others.value(QStringLiteral("rating")).isNull() && others.contains(QStringLiteral("rating")));
    QCOMPARE(others.value(QStringLiteral("add_tags")).toArray(), QJsonArray({QStringLiteral("category:comic")}));
    QCOMPARE(others.value(QStringLiteral("remove_tags")).toArray(), QJsonArray({QStringLiteral("general:sunny")}));
    QCOMPARE(jsonBodyOf(m_transport->lastRequest()).value(QStringLiteral("rating")).toString(),
             QStringLiteral("private"));
}

void TestServerClient::changesManyAlbumsAtOnce()
{
    const QStringList albums{QStringLiteral("trip #2"), QStringLiteral("garden")};
    m_transport->nextResponse = answer(200, QByteArray(R"({"items":[)") + emptyAlbum + "]}");

    const Result<QList<Album>> changed = valueOf(m_client->changeAlbums(
        albums, {{QStringLiteral("category:comic")}, {QStringLiteral("general:sunny")}}, std::nullopt));
    const HttpRequest request = m_transport->lastRequest();
    (void)valueOf(m_client->changeAlbums(albums, {}, QStringLiteral("private")));
    const QJsonObject rated = jsonBodyOf(m_transport->lastRequest());
    (void)valueOf(m_client->changeAlbums(albums, {}, QString()));
    const QJsonObject automatic = jsonBodyOf(m_transport->lastRequest());

    QVERIFY(changed.has_value());
    QCOMPARE(changed->size(), 1);
    QCOMPARE(changed->first().tag, QStringLiteral("summer_trip"));
    QCOMPARE(request.method, QByteArray("POST"));
    QCOMPARE(request.url.path(), QStringLiteral("/api/v1/albums/bulk-change"));
    const QJsonObject body = jsonBodyOf(request);
    QCOMPARE(body.value(QStringLiteral("albums")).toArray(), QJsonArray::fromStringList(albums));
    QCOMPARE(body.value(QStringLiteral("add_tags")).toArray(), QJsonArray({QStringLiteral("category:comic")}));
    QCOMPARE(body.value(QStringLiteral("remove_tags")).toArray(), QJsonArray({QStringLiteral("general:sunny")}));
    QVERIFY(!body.contains(QStringLiteral("rating")));
    QCOMPARE(rated.value(QStringLiteral("rating")).toString(), QStringLiteral("private"));
    QVERIFY(automatic.contains(QStringLiteral("rating")) && automatic.value(QStringLiteral("rating")).isNull());
}

void TestServerClient::reportsAnAlbumTagThatIsTaken()
{
    m_transport->nextResponse =
        answer(409, R"({"type":"t","title":"Album exists","status":409,"code":"album_exists","detail":"Taken."})");

    const Result<Album> changed =
        valueOf(m_client->changeAlbum(QStringLiteral("trip"), {.tag = QStringLiteral("garden")}));

    QVERIFY(!changed.has_value());
    QCOMPARE(changed.error().code, QStringLiteral("album_exists"));
}

void TestServerClient::createsAnEmptyAlbum()
{
    m_transport->nextResponse = answer(201, emptyAlbum);

    const Result<Album> created = valueOf(m_client->createAlbum({.tag = QStringLiteral("Summer trip"),
                                                                 .name = QStringLiteral("Summer!"),
                                                                 .tags = {QStringLiteral("category:comic")}}));
    const HttpRequest request = m_transport->lastRequest();
    (void)valueOf(m_client->createAlbum({.tag = QStringLiteral("garden")}));
    const QJsonObject unnamed = jsonBodyOf(m_transport->lastRequest());

    QCOMPARE(request.method, QByteArray("POST"));
    QCOMPARE(request.url.path(), QStringLiteral("/api/v1/albums"));
    QCOMPARE(jsonBodyOf(request).value(QStringLiteral("tag")).toString(), QStringLiteral("Summer trip"));
    QCOMPARE(jsonBodyOf(request).value(QStringLiteral("name")).toString(), QStringLiteral("Summer!"));
    QCOMPARE(jsonBodyOf(request).value(QStringLiteral("tags")).toArray(),
             QJsonArray({QStringLiteral("category:comic")}));
    QCOMPARE(created.value().tag, QStringLiteral("summer_trip"));
    QVERIFY(!unnamed.contains(QStringLiteral("name")));  // the server makes one from the tag
    QCOMPARE(unnamed.value(QStringLiteral("tags")).toArray(), QJsonArray());
}

void TestServerClient::asksForTheAlbumsOwnTags()
{
    m_transport->nextResponse = answer(200, R"({"items":[{"tag":"category:comic","album_count":3}]})");

    const Result<QList<TagCount>> tags = valueOf(m_client->albumTags(QStringLiteral("co"), QStringLiteral("category")));

    const QUrl url = m_transport->lastRequest().url;
    QCOMPARE(url.path(), QStringLiteral("/api/v1/album-tags"));
    QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("prefix"), QUrl::FullyDecoded),
             QStringLiteral("category:co"));
    QCOMPARE(tags.value().first().tag, QStringLiteral("category:comic"));
    QCOMPARE(tags.value().first().mediaCount, 3);
}

void TestServerClient::downloadsAFileUnderItsName()
{
    QTemporaryDir folder;
    m_transport->nextResponse = answer(200, "video bytes");
    qint64 received = 0;

    const Result<QString> path = valueOf(m_client->download(videoNamed(QStringLiteral("walk.mp4")),
                                                            folder.path(),
                                                            [&received](qint64 bytes, qint64) { received = bytes; }));

    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/media/5/file"));
    QCOMPARE(m_transport->lastRequest().sink->filePath, folder.filePath(QStringLiteral("walk.mp4.part")));
    QCOMPARE(path.value(), folder.filePath(QStringLiteral("walk.mp4")));
    QCOMPARE(filesIn(folder), QStringList{QStringLiteral("walk.mp4")});  // the part file renamed
    QFile file(path.value());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("video bytes"));
    QCOMPARE(received, 11);
}

// A download in progress holds its name too.
void TestServerClient::numbersANameThatIsTaken()
{
    QTemporaryDir folder;
    writeFile(folder, QStringLiteral("walk.mp4"), "older");
    writeFile(folder, QStringLiteral("walk (2).mp4.part"), "half");
    writeFile(folder, QStringLiteral("notes"), "older");
    m_transport->nextResponse = answer(200, "video bytes");

    QCOMPARE(valueOf(m_client->download(videoNamed(QStringLiteral("walk.mp4")), folder.path())).value(),
             folder.filePath(QStringLiteral("walk (3).mp4")));
    QCOMPARE(valueOf(m_client->download(videoNamed(QStringLiteral("notes")), folder.path())).value(),
             folder.filePath(QStringLiteral("notes (2)")));
}

// The name came from another computer.
void TestServerClient::keepsADownloadInsideTheFolder()
{
    QTemporaryDir folder;
    m_transport->nextResponse = answer(200, "video bytes");

    QCOMPARE(valueOf(m_client->download(videoNamed(QStringLiteral("../../walk.mp4")), folder.path())).value(),
             folder.filePath(QStringLiteral("walk.mp4")));
    QCOMPARE(valueOf(m_client->download(videoNamed(QStringLiteral("..")), folder.path())).value(),
             folder.filePath(QStringLiteral("walk_aaaaaaaa.mp4")));  // the stored file's name instead
}

void TestServerClient::leavesNothingAfterAnErrorAnswer()
{
    QTemporaryDir folder;
    m_transport->nextResponse =
        answer(404, R"({"type":"t","title":"Media not found","status":404,"code":"not_found"})");

    const Result<QString> path = valueOf(m_client->download(videoNamed(QStringLiteral("walk.mp4")), folder.path()));

    QVERIFY(!path.has_value());
    QCOMPARE(path.error().code, QStringLiteral("not_found"));
    QVERIFY(filesIn(folder).isEmpty());
}

void TestServerClient::reportsAFolderItCannotWriteTo()
{
    QTemporaryDir folder;
    m_transport->nextResponse = answer(200, "video bytes");

    const Result<QString> path = valueOf(
        m_client->download(videoNamed(QStringLiteral("walk.mp4")), folder.filePath(QStringLiteral("not there"))));

    QVERIFY(!path.has_value());
    QCOMPARE(path.error().code, fileUnwritableCode);
    QVERIFY(path.error().detail.contains(QStringLiteral("walk.mp4.part")));
    QVERIFY(filesIn(folder).isEmpty());
}

void TestServerClient::suggestsTags()
{
    m_transport->nextResponse = answer(200, R"({"items":[{"tag":"author:sample_artist","media_count":412},
                                                         {"tag":"author:sam_other","media_count":3}]})");

    const Result<QList<TagCount>> tags = valueOf(m_client->tags(QStringLiteral("sam"), QStringLiteral("author"), 5));

    const QUrl url = m_transport->lastRequest().url;
    QCOMPARE(url.path(), QStringLiteral("/api/v1/tags"));
    QCOMPARE(serverSideValue(url, "prefix"), QStringLiteral("sam"));
    QCOMPARE(serverSideValue(url, "namespace"), QStringLiteral("author"));
    QCOMPARE(serverSideValue(url, "limit"), QStringLiteral("5"));
    QVERIFY(tags.has_value());
    QCOMPARE(tags->size(), 2);
    QCOMPARE(tags->at(0).tag, QStringLiteral("author:sample_artist"));
    QCOMPARE(tags->at(0).mediaCount, 412);
}

void TestServerClient::countsTheMediaOfAnItemsTags()
{
    m_transport->nextResponse = answer(200, R"({"items":[{"tag":"category:photo","media_count":9000},
                                                         {"tag":"general:summer","media_count":412}]})");

    const Result<QList<TagCount>> counts = valueOf(m_client->mediaTagCounts(5));

    QCOMPARE(m_transport->lastRequest().method, QByteArray("GET"));
    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/media/5/tag-counts"));
    QVERIFY(counts.has_value());
    QCOMPARE(counts->size(), 2);
    QCOMPARE(counts->at(1).tag, QStringLiteral("general:summer"));
    QCOMPARE(counts->at(1).mediaCount, 412);
}

void TestServerClient::searchesAndSortsTheAlbums()
{
    m_transport->nextResponse = answer(200, R"({"items":[]})");

    (void)valueOf(m_client->albums({.text = QStringLiteral("category:comic summer & sea"),
                                    .sortBy = AlbumSortBy::MediaCount,
                                    .order = SortOrder::Ascending}));
    const QUrlQuery first(m_transport->lastRequest().url);
    (void)valueOf(m_client->albums({.sortBy = AlbumSortBy::TakenAt}));
    const QUrlQuery second(m_transport->lastRequest().url);
    (void)valueOf(m_client->albums({.sortBy = AlbumSortBy::Name, .order = SortOrder::Ascending}));
    const QUrlQuery third(m_transport->lastRequest().url);

    QCOMPARE(first.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded),
             QStringLiteral("category:comic summer & sea"));
    QCOMPARE(first.queryItemValue(QStringLiteral("sort")), QStringLiteral("media_count"));
    QCOMPARE(first.queryItemValue(QStringLiteral("order")), QStringLiteral("asc"));
    QCOMPARE(second.queryItemValue(QStringLiteral("sort")), QStringLiteral("taken_at"));
    QCOMPARE(second.queryItemValue(QStringLiteral("order")), QStringLiteral("desc"));
    QCOMPARE(third.queryItemValue(QStringLiteral("sort")), QStringLiteral("name"));
}

void TestServerClient::readsTheAlbums()
{
    m_transport->nextResponse = answer(200, R"({"items":[
        {"tag":"vacation_2015","name":"Florida!","rating":"private","rating_is_chosen":true,
         "tags":["category:comic","meta:2015"],"media_count":84,
         "cover":{"id":1234,"thumbnail":"/api/v1/media/1234/thumbnail?rev=2"},"last_changed_at":"2026-11-20T18:03:11Z",
         "taken_from":"2015-07-01T09:30:00","taken_to":"2015-07-14T18:00:00"},
        {"tag":"garden","name":"garden","rating":"public","rating_is_chosen":false,"tags":[],"media_count":1,
         "cover":{"id":7,"thumbnail":"/api/v1/media/7/thumbnail"},"last_changed_at":"2026-11-02T08:00:00Z",
         "taken_from":null,"taken_to":null}]})");

    const Result<QList<Album>> albums = valueOf(m_client->albums());

    const QUrl url = m_transport->lastRequest().url;
    QCOMPARE(url.path(), QStringLiteral("/api/v1/albums"));
    QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("sort")), QStringLiteral("last_changed"));
    QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("order")), QStringLiteral("desc"));
    QVERIFY(albums.has_value());
    QCOMPARE(albums->size(), 2);
    const Album vacation = albums->at(0);
    QCOMPARE(vacation.tag, QStringLiteral("vacation_2015"));
    QCOMPARE(vacation.name, QStringLiteral("Florida!"));
    QCOMPARE(vacation.mediaCount, 84);
    QCOMPARE(vacation.rating, QStringLiteral("private"));
    QVERIFY(vacation.ratingIsChosen && !albums->at(1).ratingIsChosen);
    QCOMPARE(vacation.tags, QStringList({QStringLiteral("category:comic"), QStringLiteral("meta:2015")}));
    QCOMPARE(vacation.coverThumbnailLink, QUrl(QStringLiteral("/api/v1/media/1234/thumbnail?rev=2")));
    QCOMPARE(vacation.lastChangedAt, QDateTime(QDate(2026, 11, 20), QTime(18, 3, 11), QTimeZone::UTC));
    QCOMPARE(vacation.takenFrom, QDateTime(QDate(2015, 7, 1), QTime(9, 30)));  // as on the clock there
    QVERIFY(!albums->at(1).takenFrom.isValid());
    QCOMPARE(albums->at(1).coverThumbnailLink, QUrl(QStringLiteral("/api/v1/media/7/thumbnail")));
}

// As the server answers POST /media/{id}/stream
const QByteArray streamAnswer =
    R"({"url":"/api/v1/media/5/file?t=56&exp=1795826657&sig=Ab-c_9","expires_at":"2026-11-28T00:44:17Z"})";

void TestServerClient::asksForAStreamUrl()
{
    m_transport->nextResponse = answer(200, streamAnswer);

    const Result<StreamUrl> stream = valueOf(m_client->streamUrl(5));

    QCOMPARE(m_transport->lastRequest().method, QByteArray("POST"));
    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/media/5/stream"));
    QVERIFY(stream.has_value());
    QCOMPARE(stream->url,
             QUrl(QStringLiteral("http://raspberrypi.local:8737/api/v1/media/5/file?t=56&exp=1795826657&sig=Ab-c_9")));
}

// Behind a proxy the server may live under a path of its own; the player must ask there, with the signature as sent.
void TestServerClient::keepsTheServersPathInAStreamUrl()
{
    const auto client =
        std::make_unique<ServerClient>(QUrl(QStringLiteral("https://example.org/photobook/")), m_transport);
    m_transport->nextResponse = answer(200, streamAnswer);

    const Result<StreamUrl> stream = valueOf(client->streamUrl(5));

    QVERIFY(stream.has_value());
    QCOMPARE(stream->url.toString(),
             QStringLiteral("https://example.org/photobook/api/v1/media/5/file?t=56&exp=1795826657&sig=Ab-c_9"));
}

void TestServerClient::readsAStoryboard()
{
    m_transport->nextResponse = answer(200, R"({"interval_ms":2224,"frame_count":100,"frame_width":160,
        "frame_height":90,"columns":10,"sprite":"/api/v1/media/5/storyboard/sprite"})");

    const Result<Storyboard> storyboard = valueOf(m_client->storyboard(5));

    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/media/5/storyboard"));
    QVERIFY(storyboard.has_value());
    QCOMPARE(storyboard->intervalMs, 2224);
    QCOMPARE(storyboard->frameCount, 100);
    QCOMPARE(storyboard->frameSize, QSize(160, 90));
    QCOMPARE(storyboard->columns, 10);
    QCOMPARE(storyboard->spriteUrl,
             QUrl(QStringLiteral("http://raspberrypi.local:8737/api/v1/media/5/storyboard/sprite")));
}

// A layout the previews cannot use, e.g. no frames, is no storyboard.
void TestServerClient::refusesAStoryboardWithoutFrames()
{
    m_transport->nextResponse = answer(200, R"({"interval_ms":1000,"frame_count":0,"frame_width":160,
        "frame_height":90,"columns":10,"sprite":"/api/v1/media/5/storyboard/sprite"})");

    const Result<Storyboard> storyboard = valueOf(m_client->storyboard(5));

    QVERIFY(!storyboard.has_value());
}

void TestServerClient::namesTheFieldOfACoverThatIsMissing()
{
    m_transport->nextResponse = answer(200, R"({"items":[
        {"tag":"garden","name":"garden","rating":"public","rating_is_chosen":false,"tags":[],"media_count":1,"cover":{"id":7},"last_changed_at":"2026-11-02T08:00:00Z",
         "taken_from":null,"taken_to":null}]})");

    const Result<QList<Album>> albums = valueOf(m_client->albums());

    QVERIFY(!albums.has_value());
    QCOMPARE(albums.error().code, invalidResponseCode);
    QCOMPARE(albums.error().detail, QStringLiteral("items[0].cover: thumbnail: missing"));
}

void TestServerClient::readsTheNamespaces()
{
    m_transport->nextResponse = answer(200, R"({"items":[
        {"name":"category","single_value":true,"is_builtin":true,"in_path_template":true,"user_editable":true,
         "allowed_values":null},
        {"name":"rating","single_value":true,"is_builtin":true,"in_path_template":false,"user_editable":true,
         "allowed_values":["public","private"]},
        {"name":"weather","single_value":false,"is_builtin":false,"in_path_template":false,"user_editable":true,
         "allowed_values":null},
        {"name":"meta","single_value":false,"is_builtin":true,"in_path_template":false,"user_editable":false,
         "allowed_values":null}]})");

    const Result<QList<Namespace>> namespaces = valueOf(m_client->namespaces());

    QCOMPARE(m_transport->lastRequest().url.path(), QStringLiteral("/api/v1/namespaces"));
    QVERIFY(namespaces.has_value());
    QCOMPARE(namespaces->size(), 4);
    const Namespace category = namespaces->at(0);
    QCOMPARE(category.name, QStringLiteral("category"));
    QVERIFY(category.singleValue && category.isBuiltin);
    QCOMPARE(category.allowedValues, std::nullopt);  // any name
    QCOMPARE(namespaces->at(1).allowedValues, QStringList({QStringLiteral("public"), QStringLiteral("private")}));
    QVERIFY(!namespaces->at(2).singleValue);
    QVERIFY(category.userEditable && !namespaces->at(3).userEditable);  // the server sets meta tags
}

void TestServerClient::namesTheItemThatIsWrong()
{
    m_transport->nextResponse = answer(200, R"({"items":[
        {"id":1,"device_name":"laptop","created_at":"2026-11-15T19:22:03Z","last_used_at":"2026-11-15T19:22:04Z",
         "expires_at":null,"is_current":true},
        {"device_name":"phone"}]})");

    const Result<QList<DeviceToken>> result = valueOf(m_client->devices());

    QVERIFY(!result.has_value());
    QCOMPARE(result.error().detail, QStringLiteral("items[1].id: missing"));
}

// The app's connection replaces its client, e.g. for a new server or Try Again, while requests are on their way; they
// still end, else whoever waits for them waits for good. Over the real network.
void TestServerClient::aRequestOutlivesItsClient()
{
    fakes::WebServer server;
    server.answers.insert("/api/v1/server/info",
                          fakes::webAnswer("application/json",
                                           R"({"name":"photobook-db","version":"0.3.2","api_version":1,)"
                                           R"("setup_required":false})"));
    const ServerClientFactory makeClient = createServerClientFactory();
    std::unique_ptr<ServerClient> client = makeClient(server.url({}));
    const QFuture<Result<ServerInfo>> future = client->serverInfo();

    client = makeClient(server.url({}));

    QTRY_VERIFY(future.isFinished());
    QVERIFY(!future.isCanceled());
    QVERIFY(future.result().has_value());
}

// The real network transport, against a one-answer HTTP server on this computer.
void TestServerClient::realTransportReadsAnAnswer()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    connect(&server, &QTcpServer::newConnection, &server, [&server]() {
        QTcpSocket* socket = server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, socket, [socket]() {
            socket->readAll();
            const QByteArray body =
                R"({"name":"photobook-db","version":"0.1.0","api_version":1,"setup_required":false})";
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " +
                          QByteArray::number(body.size()) + "\r\n\r\n" + body);
            socket->disconnectFromHost();
        });
    });
    const auto client = createServerClient(QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())));

    const QFuture<Result<ServerInfo>> future = client->serverInfo();

    QTRY_VERIFY(future.isFinished());
    QVERIFY(future.result().has_value());
    QCOMPARE(future.result()->name, QStringLiteral("photobook-db"));
}

void TestServerClient::realTransportReportsARefusedConnection()
{
    QTcpServer server;  // takes a free port and gives it back, so nothing listens there
    QVERIFY(server.listen(QHostAddress::LocalHost));
    const quint16 closedPort = server.serverPort();
    server.close();
    const auto client = createServerClient(QUrl(QStringLiteral("http://127.0.0.1:%1").arg(closedPort)));

    const QFuture<Result<ServerInfo>> future = client->serverInfo();

    QTRY_VERIFY(future.isFinished());
    QVERIFY(!future.result().has_value());
    QCOMPARE(future.result().error().code, networkErrorCode);
}

void TestServerClient::realTransportUploadsTheFileAsMultipart()
{
    QTemporaryDir folder;
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    QByteArray received;
    connect(&server, &QTcpServer::newConnection, &server, [&server, &received]() {
        QTcpSocket* socket = server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, socket, [socket, &received]() {
            received += socket->readAll();
            const qsizetype headerEnd = received.indexOf("\r\n\r\n");
            const QRegularExpression lengthHeader(QStringLiteral("content-length: *(\\d+)"),
                                                  QRegularExpression::CaseInsensitiveOption);
            const QRegularExpressionMatch length = lengthHeader.match(QString::fromLatin1(received.left(headerEnd)));
            if (headerEnd < 0 || !length.hasMatch() ||
                received.size() - headerEnd - 4 < length.captured(1).toLongLong())
            {
                return;  // wait for the rest of the request
            }

            const QByteArray body = beachImageJson();
            socket->write("HTTP/1.1 201 Created\r\nContent-Type: application/json\r\nConnection: close\r\n"
                          "Content-Length: " +
                          QByteArray::number(body.size()) + "\r\n\r\n" + body);
            socket->disconnectFromHost();
        });
    });
    const auto client = createServerClient(QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())));
    MediaUpload upload;
    upload.filePath = writeFile(folder, QStringLiteral("upload.jpg"), "fake jpeg bytes");
    upload.originalFilename = QStringLiteral("ławka.jpg");  // a non-ASCII name must arrive intact
    double sent = 0;
    upload.onProgress = [&sent](double share) { sent = share; };

    const QFuture<Result<Media>> future = client->uploadMedia(upload);

    QTRY_VERIFY(future.isFinished());
    QVERIFY(future.result().has_value());
    QCOMPARE(sent, 1.0);  // Qt told how the body went
    QVERIFY(received.startsWith("POST /api/v1/media HTTP/1.1"));
    const QByteArray request = received.toLower();  // header names are case-insensitive; Qt writes them lower case
    QVERIFY(request.contains("content-type: multipart/form-data; boundary="));
    QVERIFY(request.contains("content-disposition: form-data; name=\"metadata\""));
    QVERIFY(request.contains("content-disposition: form-data; name=\"file\"; filename=\"ławka.jpg\""));
    QVERIFY(request.contains("fake jpeg bytes"));
}

// Large enough to arrive in several pieces
void TestServerClient::realTransportDownloadsIntoTheFile()
{
    QTemporaryDir folder;
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    QByteArray video(3'000'000, 'v');
    video[0] = 'a';
    video[video.size() - 1] = 'z';
    answerOnce(server, fileAnswerHeader(video.size()) + video, true);
    const auto client = createServerClient(QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())));
    qint64 received = 0;
    qint64 total = 0;

    const QFuture<Result<QString>> future = client->download(
        videoNamed(QStringLiteral("walk.mp4")), folder.path(), [&received, &total](qint64 bytes, qint64 all) {
            received = bytes;
            total = all;
        });

    QTRY_VERIFY(future.isFinished());
    QCOMPARE(future.result().value(), folder.filePath(QStringLiteral("walk.mp4")));
    QCOMPARE(filesIn(folder), QStringList{QStringLiteral("walk.mp4")});
    QFile file(future.result().value());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), video);
    QCOMPARE(received, 3'000'000);
    QCOMPARE(total, 3'000'000);
}

void TestServerClient::realTransportLeavesNothingWhenADownloadBreaksOff()
{
    QTemporaryDir folder;
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    answerOnce(server, fileAnswerHeader(1000) + QByteArray(500, 'v'), true);  // half, then the connection ends
    const auto client = createServerClient(QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())));

    const QFuture<Result<QString>> future = client->download(videoNamed(QStringLiteral("walk.mp4")), folder.path());

    QTRY_VERIFY(future.isFinished());
    QVERIFY(!future.result().has_value());
    QCOMPARE(future.result().error().code, networkErrorCode);
    QVERIFY(filesIn(folder).isEmpty());
}

// Without the stop it would wait for the rest until the transfer times out (30 s).
void TestServerClient::realTransportStopsADownloadAtOnce()
{
    QTemporaryDir folder;
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    answerOnce(server, fileAnswerHeader(1000) + QByteArray(500, 'v'), false);  // half, then nothing more
    const auto client = createServerClient(QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())));
    std::stop_source stop;

    const QFuture<Result<QString>> future =
        client->download(videoNamed(QStringLiteral("walk.mp4")), folder.path(), {}, stop.get_token());

    QTRY_COMPARE(QFileInfo(folder.filePath(QStringLiteral("walk.mp4.part"))).size(), 500);
    stop.request_stop();
    QTRY_VERIFY_WITH_TIMEOUT(future.isFinished(), 2000);
    QVERIFY(!future.result().has_value());
    QCOMPARE(future.result().error().code, downloadStoppedCode);
    QVERIFY(filesIn(folder).isEmpty());
}

}  // namespace photobook::server_client

QTEST_GUILESS_MAIN(photobook::server_client::TestServerClient)
#include "TestServerClient.moc"
