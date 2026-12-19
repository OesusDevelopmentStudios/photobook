/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <optional>

#include <KLocalizedString>
#include <QDir>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTest>

#include "e2e/AppSession.hpp"
#include "e2e/EndToEndServer.hpp"

namespace photobook::e2e
{

namespace
{

using FileState = uploader::Uploader::FileState;

const QString summer = QStringLiteral("general:autotags_summer");
const QString house = QStringLiteral("general:autotags_house");
const QString beach = QStringLiteral("general:autotags_beach");
const QString hero = QStringLiteral("character:autotags_hero@e2e_auto_studio");
const QString studio = QStringLiteral("copyright:e2e_auto_studio");

// The test server has no tagger: its database is told that the server added these tags to the item, as the tagger
// leaves them. Empty if done, else what went wrong.
QString makeAutomatic(const EndToEndServer& server, int mediaId, const QStringList& tags)
{
    const QString connectionName = QStringLiteral("e2e-server-database");
    QString error;
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(QDir(server.dataDir).filePath(QStringLiteral("photobook.sqlite3")));
        database.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));  // the server may be writing
        if (!database.open())
        {
            error = database.lastError().text();
        }

        for (const QString& tag : tags)
        {
            if (!error.isEmpty())
            {
                break;
            }

            const QString namespaceName = tag.section(QLatin1Char(':'), 0, 0);
            const QString nameWithOwner = tag.section(QLatin1Char(':'), 1);
            QSqlQuery query(database);
            query.prepare(
                QStringLiteral("UPDATE media_tag SET origin = 'auto' WHERE media_id = :media AND tag_id = ("
                               "SELECT tag.id FROM tag JOIN namespace ON namespace.id = tag.namespace_id "
                               "LEFT JOIN tag AS owner ON owner.id = tag.owner_id "
                               "WHERE namespace.name = :namespace AND tag.name = :name AND owner.name IS :owner)"));
            query.bindValue(QStringLiteral(":media"), mediaId);
            query.bindValue(QStringLiteral(":namespace"), namespaceName);
            query.bindValue(QStringLiteral(":name"), nameWithOwner.section(QLatin1Char('@'), 0, 0));
            const QString owner = nameWithOwner.section(QLatin1Char('@'), 1);
            query.bindValue(QStringLiteral(":owner"), owner.isEmpty() ? QVariant() : QVariant(owner));
            if (!query.exec() || query.numRowsAffected() != 1)
            {
                error = tag + QStringLiteral(": ") +
                        (query.lastError().text().isEmpty() ? QStringLiteral("not found") : query.lastError().text());
            }
        }
    }

    QSqlDatabase::removeDatabase(connectionName);
    return error;
}

}  // namespace

// Automatic tags through a real server: the app reads them, keeps and removes them, and the server makes a kept one
// the user's. sample_user uploads one image per test, each with a marker tag of its own.
class TestEndToEndAutomaticTags : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();

    void readsTheTagsTheServerAdded();
    void keepsOneAndRemovesAnother();
    void typingAnAutomaticTagKeepsIt();
    void keepingAnOwnedTagMakesItsCopyrightTagTheUsersToo();

private:
    // Uploaded with these general or character tags, then those of them made automatic: the item as the server has it
    std::optional<server_client::Media>
    itemWith(const QString& marker, const QList<AppSession::TypedTag>& tags, const QStringList& automatic);

    std::optional<EndToEndServer> m_server;
    std::unique_ptr<AppSession> m_user;
};

void TestEndToEndAutomaticTags::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
    m_server = EndToEndServer::fromEnvironment();
    if (!m_server.has_value())
    {
        QSKIP("No server: run tests/e2e/run_end_to_end_tests.py");
    }

    m_user = std::make_unique<AppSession>();
    QVERIFY(m_user->logIn(*m_server, userName));
}

std::optional<server_client::Media> TestEndToEndAutomaticTags::itemWith(const QString& marker,
                                                                        const QList<AppSession::TypedTag>& tags,
                                                                        const QStringList& automatic)
{
    const auto [state, message] = m_user->upload(
        m_user->newSampleImage(marker), QList<AppSession::TypedTag>{{QStringLiteral("general"), marker}} + tags);
    if (state != FileState::Uploaded)
    {
        qWarning() << "upload:" << message;
        return std::nullopt;
    }

    const QList<server_client::Media> uploaded = m_user->search(QStringLiteral("general:") + marker);
    if (uploaded.size() != 1)
    {
        return std::nullopt;
    }

    const QString error = makeAutomatic(*m_server, uploaded.first().id, automatic);
    if (!error.isEmpty())
    {
        qWarning() << "making the tags automatic:" << error;
        return std::nullopt;
    }

    const QList<server_client::Media> found = m_user->search(QStringLiteral("general:") + marker);
    return found.size() == 1 ? std::optional(found.first()) : std::nullopt;
}

void TestEndToEndAutomaticTags::readsTheTagsTheServerAdded()
{
    const std::optional<server_client::Media> item =
        itemWith(QStringLiteral("autotags_read"),
                 {{QStringLiteral("general"), QStringLiteral("autotags_summer")},
                  {QStringLiteral("general"), QStringLiteral("autotags_house")}},
                 {summer});

    QVERIFY(item.has_value());
    QCOMPARE(item->autoTags, QStringList{summer});
    QVERIFY(item->tags.contains(house));
}

void TestEndToEndAutomaticTags::keepsOneAndRemovesAnother()
{
    const std::optional<server_client::Media> item =
        itemWith(QStringLiteral("autotags_keep"),
                 {{QStringLiteral("general"), QStringLiteral("autotags_summer")},
                  {QStringLiteral("general"), QStringLiteral("autotags_house")}},
                 {summer, house});
    QVERIFY(item.has_value());
    QCOMPARE(item->autoTags, (QStringList{house, summer}));

    const std::optional<server_client::Media> saved = m_user->editTags(
        *item, [](tag_editor::TagEditor& editor) { return editor.setKept(summer, true) && editor.removeTag(house); });

    QVERIFY2(saved.has_value(), qPrintable(m_user->tagEditorError()));
    QVERIFY(saved->tags.contains(summer));
    QVERIFY(!saved->tags.contains(house));
    QCOMPARE(saved->autoTags, QStringList());
    const QList<server_client::Media> found = m_user->search(QStringLiteral("general:autotags_keep"));
    QCOMPARE(found.size(), 1);
    QCOMPARE(found.first().autoTags, QStringList());  // the server has summer as the user's now
}

void TestEndToEndAutomaticTags::typingAnAutomaticTagKeepsIt()
{
    const std::optional<server_client::Media> item = itemWith(
        QStringLiteral("autotags_typed"), {{QStringLiteral("general"), QStringLiteral("autotags_beach")}}, {beach});
    QVERIFY(item.has_value());
    QCOMPARE(item->autoTags, QStringList{beach});

    const std::optional<server_client::Media> saved = m_user->editTags(*item, [](tag_editor::TagEditor& editor) {
        return editor.addTag(QStringLiteral("general"), QStringLiteral("Autotags Beach"));
    });

    QVERIFY2(saved.has_value(), qPrintable(m_user->tagEditorError()));
    QVERIFY(saved->tags.contains(beach));
    QCOMPARE(saved->autoTags, QStringList());
}

// The server lists a copyright tag as automatic while every tag of its owner is.
void TestEndToEndAutomaticTags::keepingAnOwnedTagMakesItsCopyrightTagTheUsersToo()
{
    const std::optional<server_client::Media> item =
        itemWith(QStringLiteral("autotags_owned"),
                 {{QStringLiteral("character"), QStringLiteral("autotags_hero@e2e_auto_studio")}},
                 {hero});
    QVERIFY(item.has_value());
    QCOMPARE(item->autoTags, (QStringList{hero, studio}));

    const std::optional<server_client::Media> saved =
        m_user->editTags(*item, [](tag_editor::TagEditor& editor) { return editor.setKept(hero, true); });

    QVERIFY2(saved.has_value(), qPrintable(m_user->tagEditorError()));
    QVERIFY(saved->tags.contains(studio));
    QCOMPARE(saved->autoTags, QStringList());
}

}  // namespace photobook::e2e

QTEST_GUILESS_MAIN(photobook::e2e::TestEndToEndAutomaticTags)

#include "TestEndToEndAutomaticTags.moc"
