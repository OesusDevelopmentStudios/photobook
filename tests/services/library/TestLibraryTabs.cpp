/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <optional>

#include <KLocalizedString>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "LibraryTabs.hpp"
#include "Settings.hpp"

namespace photobook::library
{

namespace
{

using Kind = LibraryTabs::Kind;
using Tab = LibraryTabs::Tab;

const Tab portraits{QStringLiteral("Portraits"), Kind::Media, {QStringLiteral("character:*")}, {}};
const Tab publicOnly{QStringLiteral("Public"), Kind::Media, {}, {QStringLiteral("rating:private")}};
const Tab albums{QStringLiteral("Albums"), Kind::Albums, {}, {}};

QStringList namesOf(const LibraryTabs& tabs)
{
    QStringList names;
    for (int row = 0; row < tabs.count(); ++row)
    {
        names.append(tabs.at(row).name);
    }

    return names;
}

}  // namespace

// The settings are in a temporary config file, never the user's real one.
class TestLibraryTabs : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void startsWithLibraryAndAlbums();
    void makesTheTabsFromTheOldSwitches_data();
    void makesTheTabsFromTheOldSwitches();
    void makesThemOnce();
    void remembersTheTabsAndTheCurrentOne();
    void refusesWhatBreaksTheRules();
    void tidiesATab();
    void tidiesAFileEditedByHand();
    void keepsTheCurrentTabCurrent();
    void goesToAMediaTabForASearch();
    void showsTheTabsAsAModel();

private:
    // New tabs read the settings, like those made when the application starts.
    void recreateTabs();

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<settings::Settings> m_settings;
    std::unique_ptr<LibraryTabs> m_tabs;
};

void TestLibraryTabs::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

void TestLibraryTabs::init()
{
    m_tabs.reset();  // before the settings it uses
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));
    recreateTabs();
}

void TestLibraryTabs::recreateTabs()
{
    m_tabs = std::make_unique<LibraryTabs>(m_settings.get());
}

void TestLibraryTabs::startsWithLibraryAndAlbums()
{
    QCOMPARE(namesOf(*m_tabs), QStringList({QStringLiteral("Library"), QStringLiteral("Albums")}));
    QCOMPARE(m_tabs->at(0).kind, Kind::Media);
    QCOMPARE(m_tabs->at(1).kind, Kind::Albums);
    QCOMPARE(m_tabs->current(), 0);
    QCOMPARE(m_tabs->currentName(), QStringLiteral("Library"));
    QCOMPARE(m_settings->libraryTabs()->size(), 2);  // saved at once
}

// As the two switches had them: a hidden tab left out, the one used last current
void TestLibraryTabs::makesTheTabsFromTheOldSwitches_data()
{
    QTest::addColumn<std::optional<bool>>("libraryShown");
    QTest::addColumn<std::optional<bool>>("albumsShown");
    QTest::addColumn<QString>("lastTab");
    QTest::addColumn<QStringList>("names");
    QTest::addColumn<int>("current");

    const QStringList both{QStringLiteral("Library"), QStringLiteral("Albums")};
    QTest::newRow("both shown, albums last") << std::optional(true) << std::optional(true) << "albums" << both << 1;
    QTest::newRow("albums hidden") << std::optional(true) << std::optional(false) << "albums"
                                   << QStringList{QStringLiteral("Library")} << 0;
    QTest::newRow("library hidden") << std::optional(false) << std::optional(true) << "library"
                                    << QStringList{QStringLiteral("Albums")} << 0;
    QTest::newRow("both hidden, by hand") << std::optional(false) << std::optional(false) << "" << both << 0;
    QTest::newRow("never set") << std::optional<bool>() << std::optional<bool>() << "" << both << 0;
}

void TestLibraryTabs::makesTheTabsFromTheOldSwitches()
{
    QFETCH(std::optional<bool>, libraryShown);
    QFETCH(std::optional<bool>, albumsShown);
    QFETCH(QString, lastTab);
    QFETCH(QStringList, names);
    QFETCH(int, current);
    m_tabs.reset();
    m_settings.reset();
    m_folder = std::make_unique<QTemporaryDir>();  // a file of its own, as the app before the tabs wrote it
    {
        KConfig file(m_folder->filePath(QStringLiteral("photobookrc")), KConfig::SimpleConfig);
        KConfigGroup library = file.group(QStringLiteral("Library"));
        if (libraryShown.has_value())
        {
            library.writeEntry("ShowLibraryTab", *libraryShown);
        }
        if (albumsShown.has_value())
        {
            library.writeEntry("ShowAlbumsTab", *albumsShown);
        }
        if (!lastTab.isEmpty())
        {
            library.writeEntry("Tab", lastTab);
        }
    }
    m_settings = std::make_unique<settings::Settings>(m_folder->filePath(QStringLiteral("photobookrc")));

    recreateTabs();

    QCOMPARE(namesOf(*m_tabs), names);
    QCOMPARE(m_tabs->current(), current);
    QCOMPARE(m_settings->currentLibraryTab(), current);
    const settings::Settings::OldLibraryTabs old = m_settings->oldLibraryTabs();
    QVERIFY(!old.libraryShown.has_value() && !old.albumsShown.has_value() && !old.current.has_value());
}

// Once the tabs are stored, they are the tabs: nothing is made again
void TestLibraryTabs::makesThemOnce()
{
    QVERIFY(m_tabs->remove(1));
    recreateTabs();

    QCOMPARE(namesOf(*m_tabs), QStringList{QStringLiteral("Library")});
}

void TestLibraryTabs::remembersTheTabsAndTheCurrentOne()
{
    QVERIFY(m_tabs->add(portraits));
    m_tabs->setCurrent(2);

    recreateTabs();

    QCOMPARE(m_tabs->count(), 3);
    QCOMPARE(m_tabs->at(2), portraits);
    QCOMPARE(m_tabs->current(), 2);
}

void TestLibraryTabs::refusesWhatBreaksTheRules()
{
    QSignalSpy countChanged(m_tabs.get(), &LibraryTabs::countChanged);

    QVERIFY(!m_tabs->add({QStringLiteral("  "), Kind::Media, {}, {}}));  // no name
    QVERIFY(!m_tabs->add(albums));                                       // a second Albums tab
    QVERIFY(!m_tabs->update(0, albums));                                 // likewise, by turning one into it
    QVERIFY(!m_tabs->update(5, portraits));
    QVERIFY(!m_tabs->move(0, 2));
    QVERIFY(!m_tabs->remove(2));
    QVERIFY(m_tabs->remove(1));
    QVERIFY(!m_tabs->remove(0));  // the last tab stays

    QCOMPARE(namesOf(*m_tabs), QStringList{QStringLiteral("Library")});
    QCOMPARE(countChanged.size(), 1);
    QVERIFY(m_tabs->add(albums));                                                     // once there is none
    QVERIFY(m_tabs->update(1, {QStringLiteral("My Albums"), Kind::Albums, {}, {}}));  // renaming it
}

void TestLibraryTabs::tidiesATab()
{
    QVERIFY(m_tabs->update(0,
                           {QStringLiteral("  Everything  "),
                            Kind::Media,
                            {QStringLiteral(" character:* "), QString(), QStringLiteral("character:*")},
                            {QStringLiteral("rating:private")}}));
    QVERIFY(m_tabs->update(1, {QStringLiteral("Albums"), Kind::Albums, {QStringLiteral("rating:public")}, {}}));

    QCOMPARE(m_tabs->at(0),
             (Tab{QStringLiteral("Everything"),
                  Kind::Media,
                  {QStringLiteral("character:*")},
                  {QStringLiteral("rating:private")}}));
    QVERIFY(m_tabs->at(1).showOnly.isEmpty());  // an Albums tab has no rules
}

void TestLibraryTabs::tidiesAFileEditedByHand()
{
    m_tabs.reset();
    m_settings->setLibraryTabs({{QStringLiteral(""), QStringLiteral("media"), {}, {}},
                                {QStringLiteral("Albums"), QStringLiteral("albums"), {}, {}},
                                {QStringLiteral("More Albums"), QStringLiteral("albums"), {}, {}},
                                {QStringLiteral("Odd"), QStringLiteral("unknown"), {}, {}}});
    m_settings->setCurrentLibraryTab(9);

    recreateTabs();

    QCOMPARE(namesOf(*m_tabs),
             QStringList({QStringLiteral("Library"), QStringLiteral("Albums"), QStringLiteral("Odd")}));
    QCOMPARE(m_tabs->at(2).kind, Kind::Media);
    QCOMPARE(m_tabs->current(), 2);  // the last one, as there is no tenth

    m_settings->setLibraryTabs({});
    recreateTabs();
    QCOMPARE(namesOf(*m_tabs), QStringList({QStringLiteral("Library"), QStringLiteral("Albums")}));
}

// Moving or removing other tabs never changes which tab is current; removing the current one makes the next current.
void TestLibraryTabs::keepsTheCurrentTabCurrent()
{
    QVERIFY(m_tabs->add(portraits));
    QVERIFY(m_tabs->add(publicOnly));  // Library, Albums, Portraits, Public
    m_tabs->setCurrent(2);
    QSignalSpy currentChanged(m_tabs.get(), &LibraryTabs::currentChanged);

    QVERIFY(m_tabs->move(2, 0));  // Portraits, Library, Albums, Public
    QCOMPARE(m_tabs->current(), 0);
    QVERIFY(m_tabs->move(3, 0));  // Public, Portraits, Library, Albums
    QCOMPARE(m_tabs->currentName(), QStringLiteral("Portraits"));
    QVERIFY(m_tabs->remove(3));  // after it: nothing changes
    QCOMPARE(m_tabs->currentName(), QStringLiteral("Portraits"));
    QVERIFY(m_tabs->remove(0));  // before it
    QCOMPARE(m_tabs->current(), 0);
    QCOMPARE(m_tabs->currentName(), QStringLiteral("Portraits"));
    QCOMPARE(currentChanged.size(), 3);  // its row changed three times

    QVERIFY(m_tabs->remove(0));  // the current one: the next takes its place
    QCOMPARE(m_tabs->currentName(), QStringLiteral("Library"));
    QCOMPARE(currentChanged.size(), 4);
    QCOMPARE(m_settings->currentLibraryTab(), 0);
}

void TestLibraryTabs::goesToAMediaTabForASearch()
{
    QVERIFY(m_tabs->add(portraits));
    m_tabs->setCurrent(2);
    m_tabs->showMedia();
    QCOMPARE(m_tabs->current(), 2);  // a media tab already: the search runs there

    m_tabs->setCurrent(1);
    m_tabs->showMedia();
    QCOMPARE(m_tabs->current(), 0);  // the first media tab

    QVERIFY(m_tabs->remove(0));
    QVERIFY(m_tabs->remove(1));  // only Albums is left
    QVERIFY(!m_tabs->hasMediaTab());
    m_tabs->showMedia();
    QCOMPARE(m_tabs->currentKind(), Kind::Albums);
}

void TestLibraryTabs::showsTheTabsAsAModel()
{
    QVERIFY(m_tabs->add(portraits));

    const QModelIndex row = m_tabs->index(2);
    QCOMPARE(m_tabs->rowCount(), 3);
    QCOMPARE(row.data(LibraryTabs::NameRole).toString(), QStringLiteral("Portraits"));
    QCOMPARE(row.data(LibraryTabs::KindRole).value<Kind>(), Kind::Media);
    QCOMPARE(row.data(LibraryTabs::ShowOnlyRole).toStringList(), QStringList{QStringLiteral("character:*")});
    QCOMPARE(m_tabs->roleNames().value(LibraryTabs::LeaveOutRole), QByteArray("leaveOut"));
    QVERIFY(m_tabs->hasMediaTab() && m_tabs->hasAlbumsTab());
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestLibraryTabs)

#include "TestLibraryTabs.moc"
