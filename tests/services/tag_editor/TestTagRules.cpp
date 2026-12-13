/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <KLocalizedString>
#include <QTest>

#include "hlp/SearchOperand.hpp"
#include "hlp/SearchTerm.hpp"
#include "hlp/TagNames.hpp"

namespace photobook::tag_editor
{

namespace
{

const QSet<QString> namespaces{
    QStringLiteral("category"),
    QStringLiteral("author"),
    QStringLiteral("character"),
    QStringLiteral("rating"),
    QStringLiteral("album"),
    QStringLiteral("general"),
};

// '^' marks the cursor in a search written for a test: the search without it, and where it was
std::pair<QString, qsizetype> searchAndCursor(const QString& marked)
{
    return {QString(marked).remove(QLatin1Char('^')), marked.indexOf(QLatin1Char('^'))};
}

// Tags as the server writes them, e.g. "rating:private"
QList<TagName> tagsFrom(const QStringList& texts)
{
    QList<TagName> tags;
    for (const QString& text : texts)
    {
        tags.append(tagFromServer(text));
    }

    return tags;
}

}  // namespace

// The rules a tag change is checked against before it is sent: the same as the server's tag names and search
// terms.
class TestTagRules : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();

    void normalisesTypedTags_data();
    void normalisesTypedTags();
    void refusesInvalidNames_data();
    void refusesInvalidNames();
    void countsCharactersNotBytes();
    void tidiesANameTypedForANamespace();
    void namesThePartThatIsWrong();
    void readsTagsAsTheServerWritesThem();
    void worksOutTheTagsAfterAChange();
    void replacesTheTagOfASingleValueNamespace();

    void refusesInvalidTerms_data();
    void refusesInvalidTerms();
    void readsAnOwnerInATerm();

    void findsTheOperandUnderTheCursor_data();
    void findsTheOperandUnderTheCursor();
    void findsNoOperandWhereNoTagIsTyped_data();
    void findsNoOperandWhereNoTagIsTyped();
    void putsAChosenTagInPlaceOfTheOperand_data();
    void putsAChosenTagInPlaceOfTheOperand();
};

void TestTagRules::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

void TestTagRules::normalisesTypedTags_data()
{
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("tag");

    QTest::newRow("capitals") << QStringLiteral("Summer") << QStringLiteral("general:summer");
    QTest::newRow("spaces") << QStringLiteral("  On the   Beach ") << QStringLiteral("general:on_the_beach");
    QTest::newRow("a colon is part of the name") << QStringLiteral("re:zero") << QStringLiteral("general:re:zero");
    QTest::newRow("unicode") << QStringLiteral("ĄĘ") << QStringLiteral("general:ąę");
    QTest::newRow("no case") << QStringLiteral("日本") << QStringLiteral("general:日本");
    QTest::newRow("an owner") << QStringLiteral("Hero@Sample Studio") << QStringLiteral("general:hero@sample_studio");
    QTest::newRow("spaces around the owner")
        << QStringLiteral(" hero @ sample studio ") << QStringLiteral("general:hero@sample_studio");
}

void TestTagRules::normalisesTypedTags()
{
    QFETCH(QString, typed);
    QFETCH(QString, tag);

    const std::expected<TagName, QString> result = tagFromTypedName(generalNamespace, typed);

    QVERIFY(result.has_value());
    QCOMPARE(result->text(), tag);
}

void TestTagRules::refusesInvalidNames_data()
{
    QTest::addColumn<QString>("typed");

    QTest::newRow("empty") << QString();
    QTest::newRow("only spaces") << QStringLiteral("   ");
    QTest::newRow("dot") << QStringLiteral(".");
    QTest::newRow("two dots") << QStringLiteral("..");
    QTest::newRow("slash") << QStringLiteral("a/b");
    QTest::newRow("backslash") << QStringLiteral("a\\b");
    QTest::newRow("comma") << QStringLiteral("a,b");
    QTest::newRow("bar") << QStringLiteral("a|b");
    QTest::newRow("parenthesis") << QStringLiteral("(a)");
    QTest::newRow("star") << QStringLiteral("a*");
    QTest::newRow("leading minus") << QStringLiteral("-a");
    QTest::newRow("tab") << QStringLiteral("a\tb");
    QTest::newRow("too long") << QString(101, QLatin1Char('a'));
    QTest::newRow("no name before the owner") << QStringLiteral("@sample_studio");
    QTest::newRow("no owner after '@'") << QStringLiteral("hero@");
    QTest::newRow("two owners") << QStringLiteral("hero@a@b");
    QTest::newRow("slash in the owner") << QStringLiteral("hero@a/b");
    QTest::newRow("owner starting with a minus") << QStringLiteral("hero@-a");
    QTest::newRow("owner too long") << QStringLiteral("hero@") + QString(101, QLatin1Char('a'));
}

void TestTagRules::refusesInvalidNames()
{
    QFETCH(QString, typed);

    const std::expected<TagName, QString> result = tagFromTypedName(generalNamespace, typed);

    QVERIFY(!result.has_value());
    QVERIFY(!result.error().isEmpty());
}

// The server counts characters, not UTF-16 units: 100 characters outside the BMP are allowed.
void TestTagRules::countsCharactersNotBytes()
{
    QString longest;
    for (int count = 0; count < 100; ++count)
    {
        longest += QStringLiteral("😀");
    }

    QVERIFY(tagFromTypedName(generalNamespace, QString(100, QLatin1Char('a'))).has_value());
    QVERIFY(tagFromTypedName(generalNamespace, longest).has_value());
    QVERIFY(!tagFromTypedName(generalNamespace, longest + QStringLiteral("😀")).has_value());
}

// In a namespace's own row: the namespace is the row's, and a ':' is part of the name.
void TestTagRules::tidiesANameTypedForANamespace()
{
    QCOMPARE(tagFromTypedName(QStringLiteral("author"), QStringLiteral(" Sample Artist "))->text(),
             QStringLiteral("author:sample_artist"));
    QCOMPARE(tagFromTypedName(QStringLiteral("general"), QStringLiteral("artist:example"))->text(),
             QStringLiteral("general:artist:example"));
    QVERIFY(!tagFromTypedName(QStringLiteral("author"), QStringLiteral("a,b")).has_value());
}

// The message says which part is wrong, as the server's does.
void TestTagRules::namesThePartThatIsWrong()
{
    QCOMPARE(tagFromTypedName(generalNamespace, QStringLiteral("hero@")).error(),
             QStringLiteral("An owner's name cannot be empty."));
    QCOMPARE(tagFromTypedName(generalNamespace, QStringLiteral("@studio")).error(),
             QStringLiteral("A tag name cannot be empty."));
    QCOMPARE(tagFromTypedName(generalNamespace, QStringLiteral("hero@a@b")).error(),
             QStringLiteral("An owner's name cannot contain '@': it separates a tag from its owner."));
}

void TestTagRules::readsTagsAsTheServerWritesThem()
{
    QCOMPARE(tagFromServer(QStringLiteral("category:photo")),
             (TagName{QStringLiteral("category"), QStringLiteral("photo"), {}}));
    QCOMPARE(tagFromServer(QStringLiteral("general:re:zero")),
             (TagName{QStringLiteral("general"), QStringLiteral("re:zero"), {}}));

    const TagName owned = tagFromServer(QStringLiteral("character:hero@sample_studio"));
    QCOMPARE(owned, (TagName{QStringLiteral("character"), QStringLiteral("hero"), QStringLiteral("sample_studio")}));
    QCOMPARE(owned.nameWithOwner(), QStringLiteral("hero@sample_studio"));
    QCOMPARE(owned.text(), QStringLiteral("character:hero@sample_studio"));
    QVERIFY(owned != tagFromServer(QStringLiteral("character:hero")));
}

void TestTagRules::worksOutTheTagsAfterAChange()
{
    const QList<TagName> current = tagsFrom({QStringLiteral("category:photo"), QStringLiteral("general:summer")});

    const QList<TagName> after =
        tagsAfterChange(current,
                        tagsFrom({QStringLiteral("general:beach"), QStringLiteral("general:summer")}),
                        tagsFrom({QStringLiteral("general:summer")}),
                        {QStringLiteral("category")});

    // Removed, then added again: kept. Added: at the end.
    QCOMPARE(
        after,
        tagsFrom(
            {QStringLiteral("category:photo"), QStringLiteral("general:beach"), QStringLiteral("general:summer")}));
}

void TestTagRules::replacesTheTagOfASingleValueNamespace()
{
    const QList<TagName> current =
        tagsFrom({QStringLiteral("category:photo"), QStringLiteral("author:restrictedUser")});
    const QSet<QString> singleValue{QStringLiteral("category")};

    const QList<TagName> newCategory =
        tagsAfterChange(current, tagsFrom({QStringLiteral("category:artwork")}), {}, singleValue);
    const QList<TagName> secondAuthor =
        tagsAfterChange(current, tagsFrom({QStringLiteral("author:normalUser")}), {}, singleValue);

    QCOMPARE(newCategory, tagsFrom({QStringLiteral("author:restrictedUser"), QStringLiteral("category:artwork")}));
    QCOMPARE(secondAuthor,
             tagsFrom({QStringLiteral("category:photo"),
                       QStringLiteral("author:restrictedUser"),
                       QStringLiteral("author:normalUser")}));
}

void TestTagRules::refusesInvalidTerms_data()
{
    QTest::addColumn<QString>("term");

    QTest::newRow("empty") << QString();
    QTest::newRow("two terms") << QStringLiteral("a b");
    QTest::newRow("empty operand") << QStringLiteral("a,,b");
    QTest::newRow("open group") << QStringLiteral("(a");
    QTest::newRow("closing too many") << QStringLiteral("a)");
    QTest::newRow("star inside") << QStringLiteral("a*b");
    QTest::newRow("not a year") << QStringLiteral("year:20x5");
    QTest::newRow("no such month") << QStringLiteral("month:2025-13");
    QTest::newRow("no such day") << QStringLiteral("date:2025-02-30");
    QTest::newRow("range backwards") << QStringLiteral("date:2025-07-14..2025-07-01");
    QTest::newRow("star with an owner") << QStringLiteral("her*@sample_studio");
    QTest::newRow("star in the owner") << QStringLiteral("hero@sample_*");
    QTest::newRow("no name before the owner") << QStringLiteral("@sample_studio");
    QTest::newRow("no owner after '@'") << QStringLiteral("hero@");
    QTest::newRow("two owners") << QStringLiteral("hero@a@b");
}

void TestTagRules::readsAnOwnerInATerm()
{
    QVERIFY(SearchTerm::parse(QStringLiteral("character:hero@sample_studio"), namespaces).has_value());
    QVERIFY(SearchTerm::parse(QStringLiteral("hero@sample_studio|-villain"), namespaces).has_value());
}

void TestTagRules::refusesInvalidTerms()
{
    QFETCH(QString, term);

    QVERIFY(!SearchTerm::parse(term, namespaces).has_value());
}

// The tag being typed in a search, for suggestions: the grammar's examples
void TestTagRules::findsTheOperandUnderTheCursor_data()
{
    QTest::addColumn<QString>("search");         // '^' is the cursor
    QTest::addColumn<QString>("typed");          // up to the cursor
    QTest::addColumn<QString>("operand");        // all of it, as a choice replaces it
    QTest::addColumn<QString>("namespaceName");  // in force; empty: none
    QTest::addColumn<bool>("endsTerm");

    const auto row = [](const char* search, const char* typed, const char* operand, const char* ns, bool endsTerm) {
        QTest::newRow(search) << QString::fromUtf8(search) << QString::fromUtf8(typed) << QString::fromUtf8(operand)
                              << QString::fromUtf8(ns) << endsTerm;
    };
    row("summ^", "summ", "summ", "", true);
    row("category:photo summ^", "summ", "summ", "", true);
    row("-su^", "su", "su", "", true);
    row("sci-f^", "sci-f", "sci-f", "", true);  // a '-' inside a name is part of it
    row("re:ze^", "re:ze", "re:ze", "", true);  // "re" is no namespace
    row("rating^", "rating", "rating", "", true);
    row("rating:^", "", "", "rating", true);
    row("Rating:p^", "p", "p", "rating", true);
    row("author:sa^", "sa", "sa", "author", true);
    row("weather:su^", "su", "su", "weather", true);     // a custom namespace
    row("rating:private|p^", "p", "p", "rating", true);  // the term's prefix holds for all of it
    row("-rating:private|-p^", "p", "p", "rating", true);
    row("category:photo,-sun^", "sun", "sun", "category", true);
    row("rating:(private|p^", "p", "p", "rating", true);  // a group still open
    row("(author:sam|be^", "be", "be", "", true);         // an operand's prefix holds for it alone
    row("(author:sam|be^)", "be", "be", "", false);
    row("author:(sam|weather:su^)", "su", "su", "weather", false);
    row("rating:(private|public),sun^", "sun", "sun", "rating", true);
    row("su^mmer|beach", "su", "summer", "", false);
    row("summer ^", "", "", "", true);
    row("summer ^beach", "", "beach", "", true);
    row("category:photo ^summer", "", "summer", "", true);
}

void TestTagRules::findsTheOperandUnderTheCursor()
{
    QFETCH(QString, search);
    QFETCH(QString, typed);
    QFETCH(QString, operand);
    QFETCH(QString, namespaceName);
    QFETCH(bool, endsTerm);
    const auto [text, cursor] = searchAndCursor(search);

    const std::optional<SearchOperand> found =
        searchOperandAt(text, cursor, namespaces + QSet<QString>{QStringLiteral("weather")});

    QVERIFY(found.has_value());
    QCOMPARE(found->typed, typed);
    QCOMPARE(text.mid(found->start, found->end - found->start), operand);
    QCOMPARE(found->namespaceName, namespaceName);
    QCOMPARE(found->endsTerm, endsTerm);
}

void TestTagRules::findsNoOperandWhereNoTagIsTyped_data()
{
    QTest::addColumn<QString>("search");

    QTest::newRow("a year") << QStringLiteral("year:20^");
    QTest::newRow("a date") << QStringLiteral("summer date:2025-07^");
    QTest::newRow("a month in a group") << QStringLiteral("(year:2025|month:2025-0^");
    QTest::newRow("a wildcard") << QStringLiteral("sum*^");
    QTest::newRow("a wildcard after the cursor") << QStringLiteral("su^m*");
}

void TestTagRules::findsNoOperandWhereNoTagIsTyped()
{
    QFETCH(QString, search);
    const auto [text, cursor] = searchAndCursor(search);

    QCOMPARE(searchOperandAt(text, cursor, namespaces), std::nullopt);
}

void TestTagRules::putsAChosenTagInPlaceOfTheOperand_data()
{
    QTest::addColumn<QString>("search");  // '^' is the cursor
    QTest::addColumn<QString>("tag");
    QTest::addColumn<QString>("completed");

    const auto row = [](const char* name, const char* search, const char* tag, const char* completed) {
        QTest::newRow(name) << QString::fromUtf8(search) << QString::fromUtf8(tag) << QString::fromUtf8(completed);
    };
    row("a general tag, bare", "summ^", "general:summer", "summer ^");
    row("after other terms", "category:photo -summ^", "general:summer", "category:photo -summer ^");
    row("another namespace, whole", "priv^", "rating:private", "rating:private ^");
    row("the prefix's namespace, bare", "rating:private|p^", "rating:public", "rating:private|public ^");
    row("in the middle of a term", "rating:p^|private", "rating:public", "rating:public^|private");
    row("before a group closes", "author:(sam|b^)", "author:bob", "author:(sam|bob^)");
    row("all of the operand", "su^mmer beach", "general:sunset", "sunset ^beach");
    row("general named", "general:sum^", "general:summer", "general:summer ^");
    row("in a group without a prefix", "(sam^|beach)", "author:sample_artist", "(author:sample_artist^|beach)");
    row("an owned tag, bare", "her^", "general:hero@sample_studio", "hero@sample_studio ^");
    row("an owned tag, whole", "her^", "character:hero@sample_studio", "character:hero@sample_studio ^");
}

void TestTagRules::putsAChosenTagInPlaceOfTheOperand()
{
    QFETCH(QString, search);
    QFETCH(QString, tag);
    QFETCH(QString, completed);
    const auto [text, cursor] = searchAndCursor(search);
    const std::optional<SearchOperand> operand = searchOperandAt(text, cursor, namespaces);
    QVERIFY(operand.has_value());

    const CompletedSearch result = completedSearch(text, *operand, tagFromServer(tag));

    const auto [expectedText, expectedCursor] = searchAndCursor(completed);
    QCOMPARE(result.text, expectedText);
    QCOMPARE(result.cursor, expectedCursor);
}

}  // namespace photobook::tag_editor

QTEST_GUILESS_MAIN(photobook::tag_editor::TestTagRules)

#include "TestTagRules.moc"
