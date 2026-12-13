/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <optional>

#include <KLocalizedString>
#include <QTest>

#include "TagSuggestions.hpp"
#include "e2e/AppSession.hpp"
#include "e2e/EndToEndServer.hpp"

namespace photobook::e2e
{

namespace
{

using FileState = uploader::Uploader::FileState;

// The tags of the image with this general tag, as the library has it
QStringList tagsOf(AppSession& session, const QString& stem)
{
    const QList<server_client::Media> found = session.search(QStringLiteral("general:") + stem);
    return found.size() == 1 ? found.first().tags : QStringList();
}

}  // namespace

// Tags with owners through a real server. sample_user uploads one image per tag: owned_hero of two owners and without
// one, and owned_villain of one; ownerRestrictedUser is restricted from character:owned_villain, written without owner.
class TestEndToEndOwners : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();

    void uploadsAnOwnedTagWithItsOwner();
    void searchesEveryOwnerOrOne();
    void refusesAWildcardWithAnOwner();
    void suggestsTheServersOwners();
    void refusesAnOwnerWhereNoneIsAllowed();
    void changesTheOwnerOfOneImagesTag();
    void aRestrictionWithoutOwnerHidesEveryOwnersTag();

private:
    std::optional<EndToEndServer> m_server;
    std::unique_ptr<AppSession> m_user;
};

void TestEndToEndOwners::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
    m_server = EndToEndServer::fromEnvironment();
    if (!m_server.has_value())
    {
        QSKIP("No server: run tests/e2e/run_end_to_end_tests.py");
    }

    m_user = std::make_unique<AppSession>();
    QVERIFY(m_user->logIn(*m_server, userName));
    const QList<QPair<QString, QString>> images{
        {QStringLiteral("owners_hero_a"), QStringLiteral("Owned Hero@E2E Studio A")},
        {QStringLiteral("owners_hero_b"), QStringLiteral("owned_hero@e2e_studio_b")},
        {QStringLiteral("owners_hero"), QStringLiteral("owned_hero")},
        {QStringLiteral("owners_villain_a"), QStringLiteral("owned_villain@e2e_studio_a")},
    };
    for (const auto& [stem, character] : images)
    {
        const auto [state, message] =
            m_user->upload(m_user->newSampleImage(stem),
                           {{QStringLiteral("character"), character}, {QStringLiteral("general"), stem}});
        QVERIFY2(state == FileState::Uploaded, qPrintable(message));
    }
}

// Typed with capitals and spaces, stored as the server writes it, with the owner's copyright tag
void TestEndToEndOwners::uploadsAnOwnedTagWithItsOwner()
{
    const QStringList tags = tagsOf(*m_user, QStringLiteral("owners_hero_a"));

    QVERIFY2(tags.contains(QStringLiteral("character:owned_hero@e2e_studio_a")), qPrintable(tags.join(u' ')));
    QVERIFY2(tags.contains(QStringLiteral("copyright:e2e_studio_a")), qPrintable(tags.join(u' ')));
    QVERIFY(!tagsOf(*m_user, QStringLiteral("owners_hero")).join(u' ').contains(QStringLiteral("copyright:")));
}

void TestEndToEndOwners::searchesEveryOwnerOrOne()
{
    const QStringList everyHero{
        QStringLiteral("owners_hero.png"), QStringLiteral("owners_hero_a.png"), QStringLiteral("owners_hero_b.png")};

    QCOMPARE(sortedFileNamesOf(m_user->search(QStringLiteral("character:owned_hero"))), everyHero);
    QCOMPARE(sortedFileNamesOf(m_user->search(QStringLiteral("character:owned_her*"))), everyHero);
    QCOMPARE(fileNamesOf(m_user->search(QStringLiteral("character:owned_hero@e2e_studio_a"))),
             QStringList{QStringLiteral("owners_hero_a.png")});
    QCOMPARE(sortedFileNamesOf(m_user->search(QStringLiteral("copyright:e2e_studio_a"))),
             QStringList({QStringLiteral("owners_hero_a.png"), QStringLiteral("owners_villain_a.png")}));
}

void TestEndToEndOwners::refusesAWildcardWithAnOwner()
{
    QVERIFY(m_user->search(QStringLiteral("character:owned_her*@e2e_studio_a")).isEmpty());

    QVERIFY2(m_user->libraryError().contains(QStringLiteral("owner")), qPrintable(m_user->libraryError()));
}

// After '@' the server's owners, each completing the name
void TestEndToEndOwners::suggestsTheServersOwners()
{
    tag_editor::TagSuggestions& suggestions = *m_user->uploadTagEditor().suggestions();
    suggestions.setNamespaceName(QStringLiteral("character"));

    suggestions.setTypedText(QStringLiteral("owned_hero@e2e_studio_"));

    QVERIFY(QTest::qWaitFor([&suggestions]() { return suggestions.count() == 2; }, answerTimeout));
    QStringList offered{suggestions.tagAt(0), suggestions.tagAt(1)};
    offered.sort();
    QCOMPARE(offered,
             QStringList({QStringLiteral("character:owned_hero@e2e_studio_a"),
                          QStringLiteral("character:owned_hero@e2e_studio_b")}));
    suggestions.setTypedText(QString());
}

// The app leaves it to the server, which says why
void TestEndToEndOwners::refusesAnOwnerWhereNoneIsAllowed()
{
    const auto [state, message] =
        m_user->upload(m_user->newSampleImage(QStringLiteral("owners_trip")),
                       {{QStringLiteral("album"), QStringLiteral("owners_trip@e2e_studio_a")}});

    QCOMPARE(state, FileState::Failed);
    QVERIFY2(message.contains(QStringLiteral("cannot have an owner")), qPrintable(message));
}

// A user changes the owner of the images being edited only: the tag off, the owned one on
void TestEndToEndOwners::changesTheOwnerOfOneImagesTag()
{
    const QList<server_client::Media> found = m_user->search(QStringLiteral("general:owners_hero"));
    QCOMPARE(found.size(), 1);

    const std::optional<server_client::Media> saved =
        m_user->editTags(found.first(), [](tag_editor::TagEditor& editor) {
            return editor.removeTag(QStringLiteral("character:owned_hero")) &&
                   editor.addTag(QStringLiteral("character"), QStringLiteral("owned_hero@e2e_studio_b"));
        });

    QVERIFY2(saved.has_value(), qPrintable(m_user->tagEditorError()));
    QVERIFY(saved->tags.contains(QStringLiteral("character:owned_hero@e2e_studio_b")));
    QVERIFY(saved->tags.contains(QStringLiteral("copyright:e2e_studio_b")));
    QVERIFY(!saved->tags.contains(QStringLiteral("character:owned_hero")));
    QCOMPARE(sortedFileNamesOf(m_user->search(QStringLiteral("copyright:e2e_studio_b"))),
             QStringList({QStringLiteral("owners_hero.png"), QStringLiteral("owners_hero_b.png")}));
}

// Written without an owner, a restriction blocks every owner's tag of the name: the user sees less, never more.
void TestEndToEndOwners::aRestrictionWithoutOwnerHidesEveryOwnersTag()
{
    AppSession restricted;
    QVERIFY2(restricted.logIn(*m_server, ownerRestrictedUserName), qPrintable(restricted.connection().errorMessage()));

    QVERIFY(restricted.search(QStringLiteral("general:owners_villain_a")).isEmpty());
    QCOMPARE(restricted.search(QStringLiteral("general:owners_hero_a")).size(), 1);
    const auto [state, message] =
        restricted.upload(restricted.newSampleImage(QStringLiteral("owners_villain_b")),
                          {{QStringLiteral("character"), QStringLiteral("owned_villain@e2e_studio_b")}});
    QCOMPARE(state, FileState::Failed);
    QVERIFY2(message.contains(QStringLiteral("Invalid tag")), qPrintable(message));
}

}  // namespace photobook::e2e

QTEST_GUILESS_MAIN(photobook::e2e::TestEndToEndOwners)

#include "TestEndToEndOwners.moc"
