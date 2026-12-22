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
#include "SearchSuggestions.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "TagSuggestions.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"

namespace photobook::tag_editor
{

namespace
{

using connection::Connection;
using fakes::FakeServer;
using fakes::namespaceJson;
using server_client::HttpRequest;

const QString serverUrl = QStringLiteral("https://photos.example.org");
const QString tagsUrl = serverUrl + QStringLiteral("/api/v1/tags");

QString prefixOf(const HttpRequest& request)
{
    return fakes::queryValue(request, QStringLiteral("prefix"));
}

QString namespaceOf(const HttpRequest& request)
{
    return fakes::queryValue(request, QStringLiteral("namespace"));
}

// The server's answer: tags that start with the prefix, most used first. "su" and "sum" find different
// tags, so a test can tell the answers apart; "many" finds more than are shown; "hero" a tag and an owned one, and
// "hero@" the latter; "old" one in use and one no item has. In copyright: the owners.
server_client::HttpResponse tagsStartingWith(const QString& prefix, const QString& namespaceName = {})
{
    QStringList names;
    if (namespaceName == QLatin1String("copyright"))
    {
        for (const QString& owner :
             {QStringLiteral("sample_studio"), QStringLiteral("studio_b"), QStringLiteral("studio_c")})
        {
            if (owner.startsWith(prefix))
            {
                names.append(QStringLiteral("copyright:") + owner);
            }
        }
    }
    else if (prefix == QLatin1String("hero"))
    {
        names = {QStringLiteral("general:hero@sample_studio"), QStringLiteral("general:hero")};
    }
    else if (prefix.startsWith(QLatin1String("hero@")) && QStringLiteral("hero@sample_studio").startsWith(prefix))
    {
        names = {QStringLiteral("general:hero@sample_studio")};
    }
    else if (prefix == QLatin1String("old"))
    {
        return fakes::jsonResponse(
            200,
            {{QStringLiteral("items"),
              QJsonArray{QJsonObject{{QStringLiteral("tag"), QStringLiteral("general:old_house")},
                                     {QStringLiteral("media_count"), 5}},
                         QJsonObject{{QStringLiteral("tag"), QStringLiteral("general:old_barn")},
                                     {QStringLiteral("media_count"), 0}}}}});
    }
    else if (prefix == QLatin1String("su"))
    {
        names = {QStringLiteral("general:sunset"), QStringLiteral("general:summer")};
    }
    else if (prefix == QLatin1String("sum"))
    {
        names = {QStringLiteral("general:summer"), QStringLiteral("album:summer_2025")};
    }
    else if (prefix == QLatin1String("many"))
    {
        for (int number = 0; number < 20; ++number)
        {
            names.append(QStringLiteral("general:many_%1").arg(number));
        }
    }

    QJsonArray items;
    int mediaCount = 100;
    for (const QString& name : names)
    {
        items.append(QJsonObject{{QStringLiteral("tag"), name}, {QStringLiteral("media_count"), mediaCount--}});
    }

    return fakes::jsonResponse(200, {{QStringLiteral("items"), items}});
}

}  // namespace

class TestTagSuggestions : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void asksOnceTypingPauses();
    void givesTheTagsMostUsedFirst();
    void clearsAtOnceWhenTheFieldIsEmptied();
    void leavesOutExcludedTags();
    void showsAtMostTen();
    void ignoresTheAnswerToOlderTyping();
    void showsNothingWhenTheServerFails();
    void asksForOneNamespace();
    void suggestsOwnersAfterTheName();
    void suggestsEveryOwnerRightAfterTheSeparator();
    void suggestsNoOwnerWithoutAName();
    void leavesOutAnOwnedTagTheItemHas();
    void givesTheOwnerOfASuggestedTag();

    void suggestsTheAlbumsOwnTags();

    void searchAsksForTheTagUnderTheCursor();
    void searchAsksEveryNamespaceWithoutAPrefix();
    void searchKnowsTheServersOwnNamespaces();
    void searchSuggestsNoDates();
    void searchPutsAChosenTagInPlace();
    void searchSuggestsNothingAfterAChoice();
    void searchCompletesOnlyTagsThereAre();
    void searchLeavesOutTagsNothingHas();
    void searchSuggestsTheAlbumsOwnTagsForAlbums();

private:
    QStringList shownTags() const;
    QList<HttpRequest> tagRequestsFor(const QString& prefix) const;
    std::unique_ptr<SearchSuggestions> createSearchSuggestions();

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::shared_ptr<FakeServer> m_server;
    std::unique_ptr<Connection> m_connection;
    std::unique_ptr<Namespaces> m_namespaces;
    std::unique_ptr<TagSuggestions> m_suggestions;
};

void TestTagSuggestions::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");  // a refused name's message is translated
}

// Logged in from the last run
void TestTagSuggestions::init()
{
    m_suggestions.reset();
    m_namespaces.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    m_settings->setServerUrl(QUrl(serverUrl));
    m_server = std::make_shared<FakeServer>();
    m_server->answerWith("GET", tagsUrl, [](const HttpRequest& request) {
        return tagsStartingWith(prefixOf(request), namespaceOf(request));
    });
    m_server->answer(
        "GET",
        serverUrl + QStringLiteral("/api/v1/namespaces"),
        fakes::jsonResponse(
            200,
            {{QStringLiteral("items"),
              QJsonArray{namespaceJson(QStringLiteral("category"), true, QJsonArray{QStringLiteral("photo")}),
                         namespaceJson(QStringLiteral("rating"), true, QJsonArray{QStringLiteral("public")}),
                         namespaceJson(QStringLiteral("general"), false),
                         namespaceJson(QStringLiteral("meta"), false),
                         namespaceJson(QStringLiteral("weather"), false)}}}));

    m_connection = fakes::keptLoginConnection(m_server, m_settings.get(), serverUrl);
    fakes::logIn(*m_connection);
    m_suggestions = std::make_unique<TagSuggestions>(m_connection.get());
}

QStringList TestTagSuggestions::shownTags() const
{
    QStringList tags;
    for (int row = 0; row < m_suggestions->rowCount(); ++row)
    {
        tags.append(m_suggestions->data(m_suggestions->index(row), TagSuggestions::TagRole).toString());
    }

    return tags;
}

QList<HttpRequest> TestTagSuggestions::tagRequestsFor(const QString& prefix) const
{
    QList<HttpRequest> asked;
    for (const HttpRequest& request : m_server->requestsTo("GET", tagsUrl))
    {
        if (prefixOf(request) == prefix)
        {
            asked.append(request);
        }
    }

    return asked;
}

std::unique_ptr<SearchSuggestions> TestTagSuggestions::createSearchSuggestions()
{
    m_namespaces = std::make_unique<Namespaces>(m_connection.get());
    return std::make_unique<SearchSuggestions>(m_connection.get(), m_namespaces.get());
}

void TestTagSuggestions::asksOnceTypingPauses()
{
    m_suggestions->setTypedText(QStringLiteral("s"));
    m_suggestions->setTypedText(QStringLiteral("su"));
    m_suggestions->setTypedText(QStringLiteral("sum"));
    QVERIFY(m_server->requestsTo("GET", tagsUrl).isEmpty());  // not while typing

    QTRY_COMPARE(m_suggestions->count(), 2);
    const QList<HttpRequest> asked = m_server->requestsTo("GET", tagsUrl);
    QCOMPARE(asked.size(), 1);
    QCOMPARE(prefixOf(asked.first()), QStringLiteral("sum"));
}

void TestTagSuggestions::givesTheTagsMostUsedFirst()
{
    m_suggestions->setTypedText(QStringLiteral("sum"));

    QTRY_COMPARE(shownTags(), QStringList({QStringLiteral("general:summer"), QStringLiteral("album:summer_2025")}));
    QCOMPARE(m_suggestions->data(m_suggestions->index(0), TagSuggestions::MediaCountRole).toInt(), 100);
    QCOMPARE(m_suggestions->roleNames().value(TagSuggestions::TagRole), QByteArray("tag"));
    QCOMPARE(m_suggestions->nameAt(1), QStringLiteral("summer_2025"));
    QCOMPARE(m_suggestions->data(m_suggestions->index(1), TagSuggestions::NameRole).toString(),
             QStringLiteral("summer_2025"));
    QVERIFY(m_suggestions->nameAt(2).isEmpty());
    QCOMPARE(m_suggestions->tagAt(1), QStringLiteral("album:summer_2025"));
    QVERIFY(m_suggestions->tagAt(2).isEmpty());
}

void TestTagSuggestions::clearsAtOnceWhenTheFieldIsEmptied()
{
    m_suggestions->setTypedText(QStringLiteral("sum"));
    QTRY_COMPARE(m_suggestions->count(), 2);

    m_suggestions->setTypedText(QStringLiteral("  "));

    QCOMPARE(m_suggestions->count(), 0);
    QTest::qWait(TagSuggestions::typingPause.count() * 2);
    QCOMPARE(m_server->requestsTo("GET", tagsUrl).size(), 1);  // the server is not asked for nothing
}

// e.g. the tags the image already has
void TestTagSuggestions::leavesOutExcludedTags()
{
    m_suggestions->setExcludedTags({QStringLiteral("general:summer")});

    m_suggestions->setTypedText(QStringLiteral("sum"));

    QTRY_COMPARE(shownTags(), QStringList({QStringLiteral("album:summer_2025")}));
}

void TestTagSuggestions::showsAtMostTen()
{
    m_suggestions->setTypedText(QStringLiteral("many"));

    QTRY_COMPARE(m_suggestions->count(), TagSuggestions::maximumCount);
    QCOMPARE(shownTags().first(), QStringLiteral("general:many_0"));  // the most used ones
}

void TestTagSuggestions::ignoresTheAnswerToOlderTyping()
{
    m_server->holdAnswers = true;
    m_suggestions->setTypedText(QStringLiteral("su"));
    QTRY_COMPARE(m_server->requestsTo("GET", tagsUrl).size(), 1);
    m_suggestions->setTypedText(QStringLiteral("sum"));
    QTRY_COMPARE(m_server->requestsTo("GET", tagsUrl).size(), 2);

    m_server->releaseAnswer(1);  // the newer answer first…
    m_server->releaseAnswers();  // …and the older one after it

    QTRY_COMPARE(m_suggestions->count(), 2);
    QTest::qWait(50);
    QCOMPARE(shownTags(), QStringList({QStringLiteral("general:summer"), QStringLiteral("album:summer_2025")}));
}

void TestTagSuggestions::showsNothingWhenTheServerFails()
{
    m_suggestions->setTypedText(QStringLiteral("sum"));
    QTRY_COMPARE(m_suggestions->count(), 2);
    m_server->answerWith("GET", tagsUrl, [](const HttpRequest&) { return fakes::problem(500, "internal"); });

    m_suggestions->setTypedText(QStringLiteral("summ"));

    QTRY_COMPARE(m_suggestions->count(), 0);
}

// For a namespace's own field: the old suggestions go at once, and the server is asked again.
void TestTagSuggestions::asksForOneNamespace()
{
    m_suggestions->setTypedText(QStringLiteral("sum"));
    QTRY_COMPARE(m_suggestions->count(), 2);

    m_suggestions->setNamespaceName(QStringLiteral("album"));

    QCOMPARE(m_suggestions->count(), 0);
    QTRY_COMPARE(m_server->requestsTo("GET", tagsUrl).size(), 2);
    QCOMPARE(namespaceOf(m_server->requestsTo("GET", tagsUrl).last()), QStringLiteral("album"));
}

// "Hero@st": the owners starting with "st", each completing the name; no count, as the tag may be new
void TestTagSuggestions::suggestsOwnersAfterTheName()
{
    m_suggestions->setNamespaceName(QStringLiteral("character"));
    m_suggestions->setTypedText(QStringLiteral("Hero@st"));

    QTRY_COMPARE(shownTags(),
                 QStringList({QStringLiteral("character:hero@studio_b"), QStringLiteral("character:hero@studio_c")}));
    const HttpRequest asked = m_server->requestsTo("GET", tagsUrl).last();
    QCOMPARE(namespaceOf(asked), QStringLiteral("copyright"));
    QCOMPARE(prefixOf(asked), QStringLiteral("st"));
    QCOMPARE(m_suggestions->nameAt(0), QStringLiteral("hero@studio_b"));
    QCOMPARE(m_suggestions->data(m_suggestions->index(0), TagSuggestions::OwnerRole).toString(),
             QStringLiteral("studio_b"));
    QCOMPARE(m_suggestions->data(m_suggestions->index(0), TagSuggestions::MediaCountRole).toInt(), -1);
    QCOMPARE(m_suggestions->roleNames().value(TagSuggestions::OwnerRole), QByteArray("owner"));
}

// Suggestions go on after '@', before anything of the owner is typed.
void TestTagSuggestions::suggestsEveryOwnerRightAfterTheSeparator()
{
    m_suggestions->setTypedText(QStringLiteral("hero@"));

    QTRY_COMPARE(shownTags(),
                 QStringList({QStringLiteral("general:hero@sample_studio"),
                              QStringLiteral("general:hero@studio_b"),
                              QStringLiteral("general:hero@studio_c")}));
}

void TestTagSuggestions::suggestsNoOwnerWithoutAName()
{
    m_suggestions->setTypedText(QStringLiteral("sum"));
    QTRY_COMPARE(m_suggestions->count(), 2);

    m_suggestions->setTypedText(QStringLiteral("@st"));
    QTRY_COMPARE(m_suggestions->count(), 0);
    m_suggestions->setTypedText(QStringLiteral("a,b@st"));  // a name the server would refuse
    QTest::qWait(TagSuggestions::typingPause.count() * 2);

    QCOMPARE(m_suggestions->count(), 0);
    QCOMPARE(m_server->requestsTo("GET", tagsUrl).size(), 1);  // only for "sum"
}

void TestTagSuggestions::leavesOutAnOwnedTagTheItemHas()
{
    m_suggestions->setExcludedTags({QStringLiteral("general:hero@studio_b")});

    m_suggestions->setTypedText(QStringLiteral("hero@st"));

    QTRY_COMPARE(shownTags(), QStringList({QStringLiteral("general:hero@studio_c")}));
}

void TestTagSuggestions::givesTheOwnerOfASuggestedTag()
{
    m_suggestions->setTypedText(QStringLiteral("hero"));

    QTRY_COMPARE(shownTags(),
                 QStringList({QStringLiteral("general:hero@sample_studio"), QStringLiteral("general:hero")}));
    QCOMPARE(m_suggestions->data(m_suggestions->index(0), TagSuggestions::OwnerRole).toString(),
             QStringLiteral("sample_studio"));
    QVERIFY(m_suggestions->data(m_suggestions->index(1), TagSuggestions::OwnerRole).toString().isEmpty());
    QCOMPARE(m_suggestions->data(m_suggestions->index(0), TagSuggestions::MediaCountRole).toInt(), 100);
}

// They have no owners, so '@' is part of a name.
void TestTagSuggestions::suggestsTheAlbumsOwnTags()
{
    m_server->answerWith("GET", serverUrl + QStringLiteral("/api/v1/album-tags"), [](const HttpRequest& request) {
        const QJsonObject item{{QStringLiteral("tag"), prefixOf(request)}, {QStringLiteral("album_count"), 0}};
        return fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray{item}}});
    });
    TagSuggestions suggestions(m_connection.get(), TagSuggestions::Purpose::AlbumTags);
    suggestions.setNamespaceName(QStringLiteral("series"));

    suggestions.setTypedText(QStringLiteral("a@b"));

    QTRY_COMPARE(suggestions.count(), 1);
    QCOMPARE(suggestions.tagAt(0), QStringLiteral("series:a@b"));
    QVERIFY(m_server->requestsTo("GET", tagsUrl).isEmpty());
}

// Over the albums' namespaces: their own tags, also of a namespace only albums have
void TestTagSuggestions::searchSuggestsTheAlbumsOwnTagsForAlbums()
{
    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/album-namespaces"),
                     fakes::jsonResponse(200,
                                         {{QStringLiteral("items"),
                                           QJsonArray{fakes::namespaceJson(QStringLiteral("category"), true),
                                                      fakes::namespaceJson(QStringLiteral("series"), false)}}}));
    m_server->answerWith("GET", serverUrl + QStringLiteral("/api/v1/album-tags"), [](const HttpRequest& request) {
        const QJsonObject item{{QStringLiteral("tag"), QString(prefixOf(request) + QStringLiteral("mic"))},
                               {QStringLiteral("album_count"), 2}};
        return fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray{item}}});
    });
    Namespaces albumNamespaces(m_connection.get(), Namespaces::Kind::Albums);
    QTRY_VERIFY(albumNamespaces.find(QStringLiteral("series")) != nullptr);
    SearchSuggestions search(m_connection.get(), &albumNamespaces);

    search.setTypedSearch(QStringLiteral("summer series:co"), 16);

    QTRY_COMPARE(search.suggestions()->count(), 1);
    QCOMPARE(search.suggestions()->tagAt(0), QStringLiteral("series:comic"));
    QVERIFY(tagRequestsFor(QStringLiteral("co")).isEmpty());  // no media tags
}

// The prefix of the term holds for the "p": ratings only
void TestTagSuggestions::searchAsksForTheTagUnderTheCursor()
{
    const auto search = createSearchSuggestions();

    search->setTypedSearch(QStringLiteral("rating:private|p summer"), 16);

    QTRY_COMPARE(tagRequestsFor(QStringLiteral("p")).size(), 1);
    QCOMPARE(namespaceOf(tagRequestsFor(QStringLiteral("p")).first()), QStringLiteral("rating"));
}

void TestTagSuggestions::searchAsksEveryNamespaceWithoutAPrefix()
{
    const auto search = createSearchSuggestions();

    search->setTypedSearch(QStringLiteral("category:photo su"), 17);

    QTRY_COMPARE(search->suggestions()->count(), 2);
    QVERIFY(namespaceOf(tagRequestsFor(QStringLiteral("su")).first()).isEmpty());
}

// A custom namespace is a prefix too, once the server's list has arrived: also for what is typed already.
void TestTagSuggestions::searchKnowsTheServersOwnNamespaces()
{
    m_server->holdAnswers = true;
    const auto search = createSearchSuggestions();
    search->setTypedSearch(QStringLiteral("weather:su"), 10);
    m_server->holdAnswers = false;

    m_server->releaseAnswers();

    QTRY_VERIFY(!tagRequestsFor(QStringLiteral("su")).isEmpty());
    QCOMPARE(namespaceOf(tagRequestsFor(QStringLiteral("su")).last()), QStringLiteral("weather"));
}

void TestTagSuggestions::searchSuggestsNoDates()
{
    const auto search = createSearchSuggestions();
    search->setTypedSearch(QStringLiteral("su"), 2);
    QTRY_COMPARE(search->suggestions()->count(), 2);

    search->setTypedSearch(QStringLiteral("su year:20"), 10);

    QCOMPARE(search->suggestions()->count(), 0);
    QTest::qWait(TagSuggestions::typingPause.count() * 2);
    QVERIFY(tagRequestsFor(QStringLiteral("20")).isEmpty());
}

void TestTagSuggestions::searchPutsAChosenTagInPlace()
{
    const auto search = createSearchSuggestions();
    QSignalSpy completed(search.get(), &SearchSuggestions::completed);
    search->setTypedSearch(QStringLiteral("category:photo su"), 17);
    QTRY_COMPARE(search->suggestions()->count(), 2);

    search->choose(5);  // not there
    QCOMPARE(completed.size(), 0);
    search->choose(1);

    QCOMPARE(completed.size(), 1);
    QCOMPARE(completed.first().at(0).toString(), QStringLiteral("category:photo summer "));
    QCOMPARE(completed.first().at(1).toInt(), 22);
    QCOMPARE(search->suggestions()->count(), 0);                           // until the search is typed on
    search->setTypedSearch(QStringLiteral("category:photo summer "), 22);  // the field, as it shows the choice
    QTest::qWait(TagSuggestions::typingPause.count() * 2);
    QCOMPARE(search->suggestions()->count(), 0);
}

// Inside a group the cursor stays at the chosen tag; an editor may read the namespaces again meanwhile.
void TestTagSuggestions::searchSuggestsNothingAfterAChoice()
{
    const auto search = createSearchSuggestions();
    search->setTypedSearch(QStringLiteral("(hero)"), 5);
    QTRY_COMPARE(search->suggestions()->count(), 2);
    search->choose(1);
    QCOMPARE(search->suggestions()->count(), 0);
    QSignalSpy changed(m_namespaces.get(), &Namespaces::changed);

    m_namespaces->load();

    QTRY_VERIFY(!changed.isEmpty());
    QTest::qWait(TagSuggestions::typingPause.count() * 2);
    QCOMPARE(search->suggestions()->count(), 0);

    m_server->answer("GET",
                     serverUrl + QStringLiteral("/api/v1/namespaces"),
                     fakes::jsonResponse(
                         200, {{QStringLiteral("items"), QJsonArray{namespaceJson(QStringLiteral("season"), false)}}}));
    m_server->holdAnswers = true;
    m_namespaces->load();
    search->setTypedSearch(QStringLiteral("season:su"), 9);  // typed on, with a namespace not known yet
    m_server->holdAnswers = false;
    m_server->releaseAnswers();

    QTRY_VERIFY(!tagRequestsFor(QStringLiteral("su")).isEmpty());
    QCOMPARE(namespaceOf(tagRequestsFor(QStringLiteral("su")).last()), QStringLiteral("season"));
}

// studio_b is an owner, but not of a hero.
void TestTagSuggestions::searchCompletesOnlyTagsThereAre()
{
    const auto search = createSearchSuggestions();
    QSignalSpy completed(search.get(), &SearchSuggestions::completed);

    search->setTypedSearch(QStringLiteral("category:photo hero@"), 20);
    QTRY_COMPARE(search->suggestions()->count(), 1);
    QCOMPARE(search->suggestions()->tagAt(0), QStringLiteral("general:hero@sample_studio"));
    search->choose(0);
    QCOMPARE(completed.at(0).at(0).toString(), QStringLiteral("category:photo hero@sample_studio "));

    search->setTypedSearch(QStringLiteral("general:hero@sa"), 15);
    QTRY_COMPARE(search->suggestions()->count(), 1);
    search->setTypedSearch(QStringLiteral("general:hero@st"), 15);
    QTRY_COMPARE(search->suggestions()->count(), 0);
    QCOMPARE(tagRequestsFor(QStringLiteral("hero@st")).size(), 1);
}

// They are still offered for adding.
void TestTagSuggestions::searchLeavesOutTagsNothingHas()
{
    const auto search = createSearchSuggestions();

    search->setTypedSearch(QStringLiteral("old"), 3);
    m_suggestions->setTypedText(QStringLiteral("old"));

    QTRY_COMPARE(search->suggestions()->count(), 1);
    QCOMPARE(search->suggestions()->tagAt(0), QStringLiteral("general:old_house"));
    QTRY_COMPARE(shownTags(), QStringList({QStringLiteral("general:old_house"), QStringLiteral("general:old_barn")}));
}

}  // namespace photobook::tag_editor

QTEST_GUILESS_MAIN(photobook::tag_editor::TestTagSuggestions)

#include "TestTagSuggestions.moc"
