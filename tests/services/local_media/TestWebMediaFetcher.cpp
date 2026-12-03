/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <stop_token>

#include <KLocalizedString>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

#include "WebMediaFetcher.hpp"

namespace photobook::local_media
{

namespace
{

// A web server on this computer: each path answers with the bytes given for it (404 otherwise), then closes the
// connection, unless the answer is held open (for stopping a fetch while it loads).
class WebServer
{
public:
    WebServer()
    {
        m_server.listen(QHostAddress::LocalHost);
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this]() {
            while (QTcpSocket* socket = m_server.nextPendingConnection())
            {
                QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket]() { answer(socket); });
            }
        });
    }

    QUrl url(const QString& path) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(m_server.serverPort()).arg(path));
    }

    QHash<QByteArray, QByteArray> answers;  // by path
    QList<QByteArray> requests;
    bool holdOpen = false;

private:
    void answer(QTcpSocket* socket)
    {
        const QByteArray request = socket->readAll();
        requests.append(request);
        const QByteArray path = request.split(' ').value(1);
        socket->write(answers.value(path, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n"));
        if (!holdOpen)
        {
            socket->disconnectFromHost();
        }
    }

    QTcpServer m_server;
};

QByteArray answer(const QByteArray& type, const QByteArray& body, const QByteArray& moreHeaders = {})
{
    return "HTTP/1.1 200 OK\r\nContent-Type: " + type + "\r\nContent-Length: " + QByteArray::number(body.size()) +
           "\r\nConnection: close\r\n" + moreHeaders + "\r\n" + body;
}

}  // namespace

class TestWebMediaFetcher : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void savesAnImageUnderItsName();
    void namesItAsTheServerSays();
    void addsTheTypesSuffix();
    void numbersANameThatIsTaken();
    void followsARedirect();
    void refusesAWebPage();
    void refusesWhatIsTooLarge();
    void refusesWhatGrowsTooLarge();
    void reportsAnAnswerThatIsAnError();
    void refusesAnythingButAWebAddress();
    void stopsWhileLoading();
    void emptiesItsFolder();

private:
    WebFetchResult fetched(const QString& path, std::stop_token stopToken = {});
    QStringList filesInFolder() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<WebServer> m_web;
    std::unique_ptr<WebMediaFetcher> m_fetcher;
};

void TestWebMediaFetcher::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

void TestWebMediaFetcher::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_web = std::make_unique<WebServer>();
    m_fetcher = std::make_unique<WebMediaFetcher>(m_folder->filePath(QStringLiteral("dropped")), 100);
}

WebFetchResult TestWebMediaFetcher::fetched(const QString& path, std::stop_token stopToken)
{
    QFuture<WebFetchResult> future = m_fetcher->fetch(m_web->url(path), std::move(stopToken));
    if (!QTest::qWaitFor([&future]() { return future.isFinished(); }))
    {
        return std::unexpected(WebFetchFailure{WebFetchError::Network, QStringLiteral("no answer in the test")});
    }

    return future.result();
}

QStringList TestWebMediaFetcher::filesInFolder() const
{
    return QDir(m_folder->filePath(QStringLiteral("dropped"))).entryList(QDir::Files, QDir::Name);
}

// The library's token goes to the library server only.
void TestWebMediaFetcher::savesAnImageUnderItsName()
{
    m_web->answers.insert("/art/lake.png", answer("image/png", "png bytes"));

    const WebFetchResult result = fetched(QStringLiteral("/art/lake.png"));

    QVERIFY2(result.has_value(), qPrintable(describe(result.error_or({}))));
    QCOMPARE(*result, m_folder->filePath(QStringLiteral("dropped/lake.png")));
    QFile file(*result);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("png bytes"));
    QCOMPARE(filesInFolder(), QStringList{QStringLiteral("lake.png")});  // no part file left
    QVERIFY(!m_web->requests.first().toLower().contains("authorization"));
}

void TestWebMediaFetcher::namesItAsTheServerSays()
{
    m_web->answers.insert("/download",
                          answer("image/webp", "webp", "Content-Disposition: inline; filename=\"sunset.webp\"\r\n"));

    QCOMPARE(fetched(QStringLiteral("/download")).value_or(QString()),
             m_folder->filePath(QStringLiteral("dropped/sunset.webp")));
}

// The viewer and the server know a file by its suffix too.
void TestWebMediaFetcher::addsTheTypesSuffix()
{
    m_web->answers.insert("/image", answer("image/jpeg; charset=binary", "jpeg"));

    QCOMPARE(fetched(QStringLiteral("/image")).value_or(QString()),
             m_folder->filePath(QStringLiteral("dropped/image.jpg")));
}

void TestWebMediaFetcher::numbersANameThatIsTaken()
{
    m_web->answers.insert("/lake.png", answer("image/png", "png"));

    QVERIFY(fetched(QStringLiteral("/lake.png")).has_value());
    QCOMPARE(fetched(QStringLiteral("/lake.png")).value_or(QString()),
             m_folder->filePath(QStringLiteral("dropped/lake (2).png")));
}

void TestWebMediaFetcher::followsARedirect()
{
    m_web->answers.insert("/old", "HTTP/1.1 302 Found\r\nLocation: /new/lake.png\r\nContent-Length: 0\r\n\r\n");
    m_web->answers.insert("/new/lake.png", answer("image/png", "png"));

    QCOMPARE(fetched(QStringLiteral("/old")).value_or(QString()),
             m_folder->filePath(QStringLiteral("dropped/lake.png")));
}

// E.g. a link to the page an image is on
void TestWebMediaFetcher::refusesAWebPage()
{
    m_web->answers.insert("/gallery", answer("text/html", "<html></html>"));

    const WebFetchResult result = fetched(QStringLiteral("/gallery"));

    QCOMPARE(result.error_or({}).error, WebFetchError::NotMedia);
    QCOMPARE(describe(result.error_or({})), QStringLiteral("The dropped address is not a photo or video."));
    QVERIFY(filesInFolder().isEmpty());
}

void TestWebMediaFetcher::refusesWhatIsTooLarge()
{
    m_web->answers.insert("/big.png", answer("image/png", QByteArray(101, 'x')));

    QCOMPARE(fetched(QStringLiteral("/big.png")).error_or({}).error, WebFetchError::TooLarge);
    QVERIFY(filesInFolder().isEmpty());
}

// Without a Content-Length, the bytes are counted as they come.
void TestWebMediaFetcher::refusesWhatGrowsTooLarge()
{
    m_web->answers.insert(
        "/big.png", "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nConnection: close\r\n\r\n" + QByteArray(101, 'x'));

    QCOMPARE(fetched(QStringLiteral("/big.png")).error_or({}).error, WebFetchError::TooLarge);
    QVERIFY(filesInFolder().isEmpty());
}

void TestWebMediaFetcher::reportsAnAnswerThatIsAnError()
{
    const WebFetchResult result = fetched(QStringLiteral("/gone.png"));  // 404

    QCOMPARE(result.error_or({}).error, WebFetchError::Network);
    QVERIFY(describe(result.error_or({})).startsWith(QStringLiteral("The dropped address could not be loaded: ")));
    QVERIFY(filesInFolder().isEmpty());
}

void TestWebMediaFetcher::refusesAnythingButAWebAddress()
{
    QFuture<WebFetchResult> future = m_fetcher->fetch(QUrl(QStringLiteral("ftp://example.org/lake.png")));

    QVERIFY(future.isFinished());
    QCOMPARE(future.result().error_or({}).error, WebFetchError::NotAWebAddress);
}

// E.g. the viewer left while the image loads
void TestWebMediaFetcher::stopsWhileLoading()
{
    m_web->holdOpen = true;
    m_web->answers.insert("/slow.png",
                          "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nContent-Length: 50\r\n\r\nthe first bytes");
    std::stop_source stop;
    QFuture<WebFetchResult> future = m_fetcher->fetch(m_web->url(QStringLiteral("/slow.png")), stop.get_token());
    QTRY_COMPARE(filesInFolder(), QStringList{QStringLiteral("slow.png.part")});

    stop.request_stop();

    QTRY_VERIFY(future.isFinished());
    QCOMPARE(future.result().error_or({}).error, WebFetchError::Stopped);
    QVERIFY(describe(future.result().error_or({})).isEmpty());
    QVERIFY(filesInFolder().isEmpty());
}

void TestWebMediaFetcher::emptiesItsFolder()
{
    m_web->answers.insert("/lake.png", answer("image/png", "png"));
    QVERIFY(fetched(QStringLiteral("/lake.png")).has_value());

    m_fetcher->emptyFolder();

    QVERIFY(filesInFolder().isEmpty());
    QVERIFY(fetched(QStringLiteral("/lake.png")).has_value());  // and it is made again
}

}  // namespace photobook::local_media

QTEST_GUILESS_MAIN(photobook::local_media::TestWebMediaFetcher)

#include "TestWebMediaFetcher.moc"
