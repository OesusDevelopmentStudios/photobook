/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <optional>

#include <QAbstractItemModelTester>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "Connection.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "Variants.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"

namespace photobook::library
{

namespace
{

using connection::Connection;
using fakes::FakeServer;
using fakes::imageJson;
using fakes::jsonResponse;
using fakes::videoJson;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString mediaUrl = serverUrl + QStringLiteral("/api/v1/media");

QString variantsUrl(int mediaId)
{
    return mediaUrl + QStringLiteral("/%1/variants").arg(mediaId);
}

server_client::HttpResponse itemsJson(const QJsonArray& items)
{
    return jsonResponse(200, {{QStringLiteral("items"), items}});
}

server_client::Media item(int mediaId, int variantCount)
{
    server_client::Media media;
    media.id = mediaId;
    media.originalFilename = QStringLiteral("photo_%1.jpg").arg(mediaId);
    media.variantCount = variantCount;
    return media;
}

QStringList namesIn(const Variants& variants)
{
    QStringList names;
    for (int row = 0; row < variants.count(); ++row)
    {
        names.append(variants.index(row).data(Variants::FileNameRole).toString());
    }

    return names;
}

const QStringList allNames{QStringLiteral("photo_1.jpg"), QStringLiteral("photo_2.jpg"), QStringLiteral("video_3.mp4")};

}  // namespace

// The server has the variants 1, 2 and 3 (a video), in this order, the variants 7 and 8, and 5 without any.
class TestVariants : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void showsTheVariantsOfAnItem();
    void asksNothingForAnItemWithoutVariants();
    void staysAtAnotherVariantOfTheSameItem();
    void ignoresTheVariantsOfAnOlderItem();
    void loadsAgainAfterAChangeElsewhere();
    void emptiesWhenLoggedOut();
    void replacesAVariantAfterItChanged();
    void asksForTheChosenOne();
    void putsAVariantFirst();
    void unlinksAnotherVariant();
    void unlinksTheOneOnScreen();
    void isEmptyWithOneLeft();
    void deletesTheOneOnScreenAndShowsTheNext();
    void deletesTheLastOneAndShowsTheOneBefore();
    void keepsEverythingWhenTheServerRefuses();
    void changesOneThingAtATime();
    void leavesANewItemAloneButTellsTheLists();
    void keepsAVariantChosenDuringTheDeletion();

private:
    void show(int mediaId);  // one of the variants 1, 2 and 3

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Variants> m_variants;
    std::unique_ptr<QAbstractItemModelTester> m_tester;
};

void TestVariants::init()
{
    m_tester.reset();
    m_variants.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    for (const int mediaId : {1, 2, 3})
    {
        m_server->answer("GET", variantsUrl(mediaId), itemsJson({imageJson(1), imageJson(2), videoJson(3, 62000)}));
        m_server->answer("POST", variantsUrl(mediaId) + QStringLiteral("/unlink"), fakes::response(204, {}));
    }

    m_server->answer("GET", variantsUrl(7), itemsJson({imageJson(7), imageJson(8)}));
    m_server->answer("POST", variantsUrl(7) + QStringLiteral("/unlink"), fakes::response(204, {}));
    m_server->answer("POST",
                     variantsUrl(2) + QStringLiteral("/first"),
                     itemsJson({imageJson(2), imageJson(1), videoJson(3, 62000)}));
    m_server->answer(
        "POST", mediaUrl + QStringLiteral("/bulk-delete"), jsonResponse(200, {{QStringLiteral("deleted"), 1}}));

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    m_variants = std::make_unique<Variants>(m_connection.get());
    m_tester = std::make_unique<QAbstractItemModelTester>(m_variants.get(),
                                                          QAbstractItemModelTester::FailureReportingMode::QtTest);
    fakes::logIn(*m_connection);
}

void TestVariants::show(int mediaId)
{
    m_variants->setMedia(item(mediaId, 3));
    QTRY_COMPARE(m_variants->count(), 3);
}

void TestVariants::showsTheVariantsOfAnItem()
{
    show(2);

    QCOMPARE(namesIn(*m_variants), allNames);
    QCOMPARE(m_variants->currentRow(), 1);
    const QModelIndex image = m_variants->index(0);
    const QModelIndex video = m_variants->index(2);
    QVERIFY(image.data(Variants::ThumbnailUrlRole).toUrl().path().endsWith(QStringLiteral("/media/1/thumbnail")));
    QVERIFY(!image.data(Variants::IsVideoRole).toBool());
    QCOMPARE(image.data(Variants::DurationTextRole).toString(), QString());
    QVERIFY(video.data(Variants::IsVideoRole).toBool());
    QCOMPARE(video.data(Variants::DurationTextRole).toString(), QStringLiteral("1:02"));
}

void TestVariants::asksNothingForAnItemWithoutVariants()
{
    show(1);
    const qsizetype requests = m_server->requests.size();

    m_variants->setMedia(item(5, 0));

    QCOMPARE(m_variants->count(), 0);
    QCOMPARE(m_variants->currentRow(), -1);
    m_variants->setMedia(std::nullopt);
    QCOMPARE(m_variants->count(), 0);
    QCOMPARE(m_server->requests.size(), requests);
}

void TestVariants::staysAtAnotherVariantOfTheSameItem()
{
    show(1);
    const qsizetype requests = m_server->requests.size();
    QSignalSpy reset(m_variants.get(), &Variants::modelReset);
    QSignalSpy currentRowChanged(m_variants.get(), &Variants::currentRowChanged);

    m_variants->setMedia(item(3, 3));

    QCOMPARE(m_variants->currentRow(), 2);
    QCOMPARE(currentRowChanged.size(), 1);
    QCOMPARE(reset.size(), 0);
    QCOMPARE(m_server->requests.size(), requests);
}

void TestVariants::ignoresTheVariantsOfAnOlderItem()
{
    m_server->holdAnswers = true;
    m_variants->setMedia(item(1, 3));
    m_variants->setMedia(item(7, 2));

    m_server->releaseAnswer(1);
    QTRY_COMPARE(m_variants->count(), 2);
    m_server->releaseAnswers();
    QCoreApplication::processEvents();

    QCOMPARE(namesIn(*m_variants), QStringList({QStringLiteral("photo_7.jpg"), QStringLiteral("photo_8.jpg")}));
}

// E.g. linked in an album while the viewer is under it
void TestVariants::loadsAgainAfterAChangeElsewhere()
{
    const qsizetype requests = m_server->requests.size();
    m_variants->reload();  // nothing on screen
    m_variants->setMedia(item(2, 0));
    QCOMPARE(m_server->requests.size(), requests);

    m_variants->reload();

    QTRY_COMPARE(m_variants->count(), 3);
    QCOMPARE(m_variants->currentRow(), 1);
}

void TestVariants::emptiesWhenLoggedOut()
{
    show(1);

    m_connection->logOut();

    QTRY_COMPARE(m_variants->count(), 0);
}

void TestVariants::replacesAVariantAfterItChanged()
{
    show(1);
    QSignalSpy dataChanged(m_variants.get(), &Variants::dataChanged);
    server_client::Media changed = item(2, 3);
    changed.originalFilename = QStringLiteral("beach.jpg");

    m_variants->replaceMedia(changed);
    m_variants->replaceMedia(item(5, 0));  // none of them

    QCOMPARE(dataChanged.size(), 1);
    QCOMPARE(namesIn(*m_variants).at(1), QStringLiteral("beach.jpg"));
}

void TestVariants::asksForTheChosenOne()
{
    show(1);
    QSignalSpy chosen(m_variants.get(), &Variants::chosen);

    m_variants->choose(0);  // on screen already
    m_variants->choose(3);
    m_variants->choose(-1);
    QCOMPARE(chosen.size(), 0);
    m_variants->choose(2);

    QCOMPARE(chosen.size(), 1);
    QCOMPARE(chosen.first().first().value<server_client::Media>().id, 3);
}

void TestVariants::putsAVariantFirst()
{
    show(2);
    QSignalSpy regrouped(m_variants.get(), &Variants::regrouped);
    const qsizetype requests = m_server->requests.size();
    m_variants->putFirst(0);  // it is
    QCOMPARE(m_server->requests.size(), requests);

    m_variants->putFirst(1);

    QTRY_COMPARE(regrouped.size(), 1);
    QCOMPARE(regrouped.first().at(0).value<QList<int>>(), QList<int>({1, 2, 3}));
    QCOMPARE(regrouped.first().at(1).value<QList<int>>(), QList<int>{1});
    QCOMPARE(namesIn(*m_variants).first(), QStringLiteral("photo_2.jpg"));
    QCOMPARE(m_variants->currentRow(), 0);  // the same one on screen
    QVERIFY(!m_variants->isChanging());
}

void TestVariants::unlinksAnotherVariant()
{
    show(2);
    QSignalSpy regrouped(m_variants.get(), &Variants::regrouped);

    m_variants->unlink(0);

    QTRY_COMPARE(regrouped.size(), 1);
    QCOMPARE(regrouped.first().at(0).value<QList<int>>(), QList<int>({1, 2, 3}));
    QCOMPARE(regrouped.first().at(1).value<QList<int>>(), QList<int>({2, 1}));  // one of each group that is left
    QCOMPARE(namesIn(*m_variants), allNames.mid(1));
    QCOMPARE(m_variants->currentRow(), 0);
}

void TestVariants::unlinksTheOneOnScreen()
{
    show(2);
    QSignalSpy regrouped(m_variants.get(), &Variants::regrouped);
    QSignalSpy chosen(m_variants.get(), &Variants::chosen);

    m_variants->unlink(1);

    QTRY_COMPARE(regrouped.size(), 1);
    QCOMPARE(m_variants->count(), 0);
    QCOMPARE(m_variants->currentRow(), -1);
    QCOMPARE(chosen.size(), 0);  // it stays on screen
}

void TestVariants::isEmptyWithOneLeft()
{
    m_variants->setMedia(item(8, 2));
    m_server->answer("GET", variantsUrl(8), itemsJson({imageJson(7), imageJson(8)}));
    m_variants->setMedia(std::nullopt);
    m_variants->setMedia(item(8, 2));
    QTRY_COMPARE(m_variants->count(), 2);

    m_variants->unlink(0);

    QTRY_COMPARE(m_variants->count(), 0);
}

void TestVariants::deletesTheOneOnScreenAndShowsTheNext()
{
    show(2);
    QSignalSpy chosen(m_variants.get(), &Variants::chosen);
    QSignalSpy regrouped(m_variants.get(), &Variants::regrouped);

    m_variants->deleteCurrent();

    QTRY_COMPARE(regrouped.size(), 1);
    const auto deletions = m_server->requestsTo("POST", mediaUrl + QStringLiteral("/bulk-delete"));
    QCOMPARE(deletions.size(), 1);
    QCOMPARE(QJsonDocument::fromJson(deletions.first().body).object().value(QStringLiteral("media_ids")).toArray(),
             QJsonArray({2}));
    QCOMPARE(chosen.size(), 1);
    QCOMPARE(chosen.first().first().value<server_client::Media>().id, 3);
    QCOMPARE(namesIn(*m_variants), QStringList({allNames.first(), allNames.last()}));
    QCOMPARE(m_variants->currentRow(), 1);
    QCOMPARE(regrouped.first().at(0).value<QList<int>>(), QList<int>({1, 2, 3}));
    QCOMPARE(regrouped.first().at(1).value<QList<int>>(), QList<int>{1});
}

void TestVariants::deletesTheLastOneAndShowsTheOneBefore()
{
    show(3);
    QSignalSpy chosen(m_variants.get(), &Variants::chosen);

    m_variants->deleteCurrent();

    QTRY_COMPARE(chosen.size(), 1);
    QCOMPARE(chosen.first().first().value<server_client::Media>().id, 2);
    QCOMPARE(m_variants->currentRow(), 1);
}

void TestVariants::keepsEverythingWhenTheServerRefuses()
{
    show(2);
    m_server->answer("POST", variantsUrl(2) + QStringLiteral("/first"), fakes::problem(404, "not_found"));
    m_server->answer("POST", variantsUrl(2) + QStringLiteral("/unlink"), fakes::problem(404, "not_found"));
    m_server->answer("POST", mediaUrl + QStringLiteral("/bulk-delete"), fakes::problem(403, "delete_not_allowed"));
    QSignalSpy changeFailed(m_variants.get(), &Variants::changeFailed);
    QSignalSpy deleteFailed(m_variants.get(), &Variants::deleteFailed);
    QSignalSpy regrouped(m_variants.get(), &Variants::regrouped);

    m_variants->putFirst(1);
    QTRY_COMPARE(changeFailed.size(), 1);
    m_variants->unlink(1);
    QTRY_COMPARE(changeFailed.size(), 2);
    m_variants->deleteCurrent();
    QTRY_COMPARE(deleteFailed.size(), 1);

    QVERIFY(changeFailed.at(0).first().toString().startsWith(QStringLiteral("The first variant did not change: ")));
    QVERIFY(changeFailed.at(1).first().toString().startsWith(QStringLiteral("Nothing was unlinked: ")));
    QVERIFY(deleteFailed.first().first().toString().startsWith(QStringLiteral("Nothing was deleted: ")));
    QCOMPARE(regrouped.size(), 0);
    QCOMPARE(namesIn(*m_variants), allNames);
    QCOMPARE(m_variants->currentRow(), 1);
    QVERIFY(!m_variants->isChanging());
}

void TestVariants::changesOneThingAtATime()
{
    show(2);
    QSignalSpy regrouped(m_variants.get(), &Variants::regrouped);
    m_server->holdAnswers = true;
    const qsizetype requests = m_server->requests.size();

    m_variants->unlink(0);
    m_variants->unlink(2);
    m_variants->putFirst(1);
    m_variants->deleteCurrent();

    QVERIFY(m_variants->isChanging());
    QCOMPARE(m_server->requests.size(), requests + 1);
    m_server->releaseAnswers();
    QTRY_COMPARE(regrouped.size(), 1);
    QVERIFY(!m_variants->isChanging());
}

// The user stepped on before the answer came.
void TestVariants::leavesANewItemAloneButTellsTheLists()
{
    m_variants->setMedia(item(7, 2));
    QTRY_COMPARE(m_variants->count(), 2);
    QSignalSpy regrouped(m_variants.get(), &Variants::regrouped);
    QSignalSpy chosen(m_variants.get(), &Variants::chosen);
    const auto stepOnDuring = [this](auto change) {
        show(2);
        m_server->holdAnswers = true;
        change();
        m_server->holdAnswers = false;
        m_variants->setMedia(item(7, 2));
        QTRY_COMPARE(m_variants->count(), 2);
        m_server->releaseAnswers();
    };

    stepOnDuring([this]() { m_variants->putFirst(1); });
    QTRY_COMPARE(regrouped.size(), 1);
    stepOnDuring([this]() { m_variants->unlink(0); });
    QTRY_COMPARE(regrouped.size(), 2);
    stepOnDuring([this]() { m_variants->deleteCurrent(); });
    QTRY_COMPARE(regrouped.size(), 3);

    QCOMPARE(chosen.size(), 0);
    QCOMPARE(namesIn(*m_variants), QStringList({QStringLiteral("photo_7.jpg"), QStringLiteral("photo_8.jpg")}));
    QCOMPARE(m_variants->currentRow(), 0);
}

void TestVariants::keepsAVariantChosenDuringTheDeletion()
{
    show(1);
    QSignalSpy regrouped(m_variants.get(), &Variants::regrouped);
    QSignalSpy chosen(m_variants.get(), &Variants::chosen);
    m_server->holdAnswers = true;
    m_variants->deleteCurrent();

    m_variants->setMedia(item(3, 3));
    m_server->releaseAnswers();

    QTRY_COMPARE(regrouped.size(), 1);
    QCOMPARE(chosen.size(), 0);
    QCOMPARE(namesIn(*m_variants), allNames.mid(1));
    QCOMPARE(m_variants->currentRow(), 1);
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestVariants)

#include "TestVariants.moc"
