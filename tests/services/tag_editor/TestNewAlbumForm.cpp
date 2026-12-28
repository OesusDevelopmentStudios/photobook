/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QJsonArray>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "Connection.hpp"
#include "Namespaces.hpp"
#include "NewAlbumForm.hpp"
#include "Settings.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"
#include "fakes/TagRows.hpp"

namespace photobook::tag_editor
{

namespace
{

using connection::Connection;
using fakes::FakeServer;
using fakes::namespaceJson;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString albumsUrl = serverUrl + QStringLiteral("/api/v1/albums");

}  // namespace

// The server has the album summer_trip, and the album categories comic and portfolio.
class TestNewAlbumForm : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void startsWithTheTypedName();
    void theTagFollowsTheNameUntilTyped();
    void startingAgainEmptiesIt();
    void offersTheCategoriesTheAdminAllows();
    void confirmsATagNoAlbumHas();
    void refusesATagAnAlbumHas();
    void refusesAnInvalidTagWithoutAsking();
    void refusesAnOwner();
    void ignoresAnAnswerAfterStartingAgain();

private:
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Namespaces> m_albumNamespaces;
    std::unique_ptr<NewAlbumForm> m_form;
};

void TestNewAlbumForm::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

void TestNewAlbumForm::init()
{
    m_form.reset();
    m_albumNamespaces.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    const QJsonArray categories{QStringLiteral("comic"), QStringLiteral("portfolio")};
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/album-namespaces"),
                     fakes::jsonResponse(200,
                                         {{QStringLiteral("items"),
                                           QJsonArray{namespaceJson(QStringLiteral("category"), true, categories),
                                                      namespaceJson(QStringLiteral("general"), false)}}}));
    m_server->answer(
        "GET",
        albumsUrl + QStringLiteral("/summer_trip"),
        fakes::jsonResponse(
            200, fakes::albumJson(QStringLiteral("summer_trip"), 1, 9, QStringLiteral("2026-11-20T18:03:11Z"))));

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_albumNamespaces = std::make_unique<Namespaces>(m_connection.get(), Namespaces::Kind::Albums);
    m_form = std::make_unique<NewAlbumForm>(m_connection.get(), m_albumNamespaces.get());
}

void TestNewAlbumForm::startsWithTheTypedName()
{
    m_form->start(QStringLiteral(" Garden Party "));

    QCOMPARE(m_form->name(), QStringLiteral("Garden Party"));
    QCOMPARE(m_form->tag(), QStringLiteral("garden_party"));  // as the server would write it
    QVERIFY(m_form->category().isEmpty());
}

void TestNewAlbumForm::theTagFollowsTheNameUntilTyped()
{
    m_form->start({});

    m_form->setName(QStringLiteral("Garden"));
    const QString followed = m_form->tag();
    m_form->setTag(QStringLiteral("garden_2026"));
    m_form->setName(QStringLiteral("Garden Party"));

    QCOMPARE(followed, QStringLiteral("garden"));
    QCOMPARE(m_form->tag(), QStringLiteral("garden_2026"));
}

void TestNewAlbumForm::startingAgainEmptiesIt()
{
    m_form->start({});
    m_form->setTag(QStringLiteral("garden_2026"));
    m_form->setCategory(QStringLiteral("comic"));
    m_form->confirm();
    QTRY_VERIFY(!m_form->isBusy());
    m_form->setTag(QStringLiteral("a/b"));
    m_form->confirm();
    QVERIFY(!m_form->errorMessage().isEmpty());

    m_form->start(QStringLiteral("Beach"));

    QCOMPARE(m_form->tag(), QStringLiteral("beach"));  // follows the name again
    QVERIFY(m_form->category().isEmpty());
    QVERIFY(m_form->errorMessage().isEmpty());
}

void TestNewAlbumForm::offersTheCategoriesTheAdminAllows()
{
    QSignalSpy categoriesChanged(m_form.get(), &NewAlbumForm::categoriesChanged);

    m_form->start({});

    QTRY_COMPARE(m_form->categories(), QStringList({QStringLiteral("comic"), QStringLiteral("portfolio")}));
    QVERIFY(categoriesChanged.count() > 0);
}

void TestNewAlbumForm::confirmsATagNoAlbumHas()
{
    QSignalSpy confirmed(m_form.get(), &NewAlbumForm::confirmed);
    m_form->start(QStringLiteral(" Garden Party "));
    m_form->setCategory(QStringLiteral("comic"));
    m_server->holdAnswers = true;

    m_form->confirm();

    QTRY_COMPARE(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/garden_party")).size(), 1);
    QVERIFY(m_form->isBusy());
    m_server->releaseAnswers();
    QTRY_COMPARE(confirmed.count(), 1);
    QCOMPARE(confirmed.first(),
             QVariantList({QStringLiteral("garden_party"), QStringLiteral("Garden Party"), QStringLiteral("comic")}));
    QCOMPARE(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/garden_party")).size(), 1);
    QVERIFY(!m_form->isBusy());
    QVERIFY(m_form->errorMessage().isEmpty());
    QVERIFY(m_server->requestsTo("POST", albumsUrl).isEmpty());  // made only when the changes are saved
}

void TestNewAlbumForm::refusesATagAnAlbumHas()
{
    QSignalSpy confirmed(m_form.get(), &NewAlbumForm::confirmed);
    m_form->start(QStringLiteral("Summer Trip"));

    m_form->confirm();

    QTRY_COMPARE(m_form->errorMessage(), i18nc("@info", "An album has this tag already."));
    QVERIFY(!m_form->isBusy());
    QCOMPARE(confirmed.count(), 0);
}

void TestNewAlbumForm::refusesAnInvalidTagWithoutAsking()
{
    QSignalSpy confirmed(m_form.get(), &NewAlbumForm::confirmed);
    m_form->start(QStringLiteral("Trips/2026"));

    m_form->confirm();

    QVERIFY(!m_form->errorMessage().isEmpty());
    QCOMPARE(confirmed.count(), 0);
    QVERIFY(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/trips/2026")).isEmpty());
}

// "@" separates a tag from its owner, and albums have none.
void TestNewAlbumForm::refusesAnOwner()
{
    QSignalSpy confirmed(m_form.get(), &NewAlbumForm::confirmed);
    m_form->start(QStringLiteral("trip@sample_studio"));

    m_form->confirm();

    QVERIFY(!m_form->errorMessage().isEmpty());
    QCOMPARE(confirmed.count(), 0);
}

// The window was closed and opened again for another album meanwhile.
void TestNewAlbumForm::ignoresAnAnswerAfterStartingAgain()
{
    QSignalSpy confirmed(m_form.get(), &NewAlbumForm::confirmed);
    m_form->start(QStringLiteral("Garden"));
    m_server->holdAnswers = true;
    m_form->confirm();
    QTRY_COMPARE(m_server->requestsTo("GET", albumsUrl + QStringLiteral("/garden")).size(), 1);

    m_form->start(QStringLiteral("Beach"));
    m_server->releaseAnswers();

    QTest::qWait(50);
    QCOMPARE(confirmed.count(), 0);
    QVERIFY(!m_form->isBusy());
}

}  // namespace photobook::tag_editor

QTEST_GUILESS_MAIN(photobook::tag_editor::TestNewAlbumForm)

#include "TestNewAlbumForm.moc"
