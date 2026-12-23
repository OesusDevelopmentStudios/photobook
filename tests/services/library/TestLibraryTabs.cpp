/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <optional>

#include <KConfigGroup>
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

const Tab portraits{QStringLiteral("Portraits"), Kind::Media, QStringLiteral("character:*")};
const Tab publicOnly{QStringLiteral("Public"), Kind::Media, QStringLiteral("-rating:private")};
const Tab albums{QStringLiteral("Albums"), Kind::Albums, {}};

QStringList namesOf(const LibraryTabs& tabs)
{
    QStringList names;
    for (int row = 0; row < tabs.count(); ++row)
    {
        names.append(tabs.at(row).name);
    }

    return names;
}

// As a drag along the tab bar does
void drag(LibraryTabs& tabs, int from, int to)
{
    QVERIFY(tabs.startMove(from));
    tabs.previewMove(to);
    tabs.finishMove();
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
    void hasAsManyTabsOfEachKindAsWanted();
    void keepsEachTabsSort();
    void keepsEachTabsGroup();
    void takesTheAlbumSortOfAnOlderVersion();
    void tidiesATab();
    void tidiesAFileEditedByHand();
    void keepsTheCurrentTabCurrent();
    void goesToAMediaTabForASearch();
    void goesToAnAlbumTabForAnAlbumSearch();
    void showsTheTabsAsAModel();
    void editsTabsAsTheSettingsDo();
    void previewsAMoveAndSavesItOnTheDrop();
    void putsBackACancelledMove();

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

// Library and Albums, also a tab the old switches hid; the one used last current
void TestLibraryTabs::makesTheTabsFromTheOldSwitches_data()
{
    QTest::addColumn<std::optional<bool>>("libraryShown");
    QTest::addColumn<std::optional<bool>>("albumsShown");
    QTest::addColumn<QString>("lastTab");
    QTest::addColumn<int>("current");

    QTest::newRow("both shown, albums last") << std::optional(true) << std::optional(true) << "albums" << 1;
    QTest::newRow("albums hidden") << std::optional(true) << std::optional(false) << "library" << 0;
    QTest::newRow("library hidden") << std::optional(false) << std::optional(true) << "albums" << 1;
    QTest::newRow("both hidden, by hand") << std::optional(false) << std::optional(false) << "" << 0;
    QTest::newRow("never set") << std::optional<bool>() << std::optional<bool>() << "" << 0;
}

void TestLibraryTabs::makesTheTabsFromTheOldSwitches()
{
    QFETCH(std::optional<bool>, libraryShown);
    QFETCH(std::optional<bool>, albumsShown);
    QFETCH(QString, lastTab);
    QFETCH(int, current);
    m_tabs.reset();
    m_settings.reset();
    m_folder = std::make_unique<QTemporaryDir>();  // a file of its own, as the app before the tabs wrote it
    const QString file = m_folder->filePath(QStringLiteral("photobookrc"));
    {
        KConfig config(file, KConfig::SimpleConfig);
        KConfigGroup library = config.group(QStringLiteral("Library"));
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
    m_settings = std::make_unique<settings::Settings>(file);

    recreateTabs();

    QCOMPARE(namesOf(*m_tabs), QStringList({QStringLiteral("Library"), QStringLiteral("Albums")}));
    QCOMPARE(m_tabs->current(), current);
    QCOMPARE(m_settings->currentLibraryTab(), current);
    const KConfig config(file, KConfig::SimpleConfig);
    QCOMPARE(config.group(QStringLiteral("Library")).keyList(), QStringList{QStringLiteral("Tab")});  // switches gone
}

// Once the tabs are stored, they are the tabs: nothing is made again
void TestLibraryTabs::makesThemOnce()
{
    QVERIFY(m_tabs->update(0, {QStringLiteral("Everything"), Kind::Media, {}}));
    recreateTabs();

    QCOMPARE(namesOf(*m_tabs), QStringList({QStringLiteral("Everything"), QStringLiteral("Albums")}));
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

// Always at least one tab of each kind
void TestLibraryTabs::refusesWhatBreaksTheRules()
{
    QSignalSpy countChanged(m_tabs.get(), &LibraryTabs::countChanged);

    QVERIFY(!m_tabs->add({QStringLiteral("  "), Kind::Media, {}}));  // no name
    QVERIFY(!m_tabs->update(0, albums));                             // the last of its kind, either way
    QVERIFY(!m_tabs->update(1, portraits));
    QVERIFY(!m_tabs->update(5, portraits));
    QVERIFY(!m_tabs->startMove(2));
    QVERIFY(!m_tabs->remove(2));
    QVERIFY(!m_tabs->remove(1));  // the last album tab
    QVERIFY(!m_tabs->remove(0));  // the last media tab

    QCOMPARE(namesOf(*m_tabs), QStringList({QStringLiteral("Library"), QStringLiteral("Albums")}));
    QCOMPARE(countChanged.size(), 0);
    // As the settings ask
    QVERIFY(!m_tabs->isRemovable(0) && !m_tabs->isRemovable(1) && !m_tabs->isRemovable(2));
    QVERIFY(!m_tabs->mayChangeKind(0) && !m_tabs->mayChangeKind(1));
    QVERIFY(m_tabs->add(portraits));
    QVERIFY(m_tabs->isRemovable(0) && !m_tabs->isRemovable(1) && m_tabs->isRemovable(2));
    QVERIFY(m_tabs->mayChangeKind(0) && !m_tabs->mayChangeKind(1));
    QVERIFY(m_tabs->remove(0));                                                   // not the last media tab now
    QVERIFY(m_tabs->update(0, {QStringLiteral("My Albums"), Kind::Albums, {}}));  // renaming the album tab
}

// Several album tabs, each with its filter; a tab may become the other kind while one of its kind stays.
void TestLibraryTabs::hasAsManyTabsOfEachKindAsWanted()
{
    const Tab comics{QStringLiteral("Comics"), Kind::Albums, QStringLiteral("category:comic")};
    QVERIFY(m_tabs->add(comics));
    QVERIFY(m_tabs->add(portraits));  // Library, Albums, Comics, Portraits

    QVERIFY(m_tabs->setKind(1, Kind::Media));   // Comics still shows albums
    QVERIFY(!m_tabs->setKind(2, Kind::Media));  // the last album tab
    QVERIFY(m_tabs->remove(3));

    QCOMPARE(m_tabs->at(1).kind, Kind::Media);
    QCOMPARE(m_tabs->at(2), comics);
    recreateTabs();
    QCOMPARE(m_tabs->at(2), comics);
    QCOMPARE(m_tabs->tabAt(2).value(QStringLiteral("query")).toString(), QStringLiteral("category:comic"));
}

// The current tab keeps the sort chosen for it; another kind drops it, as it means nothing there. The filter stays.
void TestLibraryTabs::keepsEachTabsSort()
{
    QVERIFY(m_tabs->add(portraits));
    QSignalSpy currentChanged(m_tabs.get(), &LibraryTabs::currentChanged);
    QSignalSpy dataChanged(m_tabs.get(), &LibraryTabs::dataChanged);
    m_tabs->setCurrent(2);
    currentChanged.clear();

    m_tabs->setCurrentSort(QStringLiteral("oldest_first"));

    QCOMPARE(m_tabs->at(2).sort, QStringLiteral("oldest_first"));
    QCOMPARE(currentChanged.size(), 0);  // what it shows was sorted that way already
    QCOMPARE(dataChanged.size(), 1);
    QVERIFY(m_tabs->at(0).sort.isEmpty());
    recreateTabs();
    QCOMPARE(m_tabs->at(2).sort, QStringLiteral("oldest_first"));
    QVERIFY(m_tabs->updateTab(2, QStringLiteral("Faces"), QStringLiteral("character:*")));
    QCOMPARE(m_tabs->at(2).sort, QStringLiteral("oldest_first"));
    QVERIFY(m_tabs->setKind(2, Kind::Albums));
    QVERIFY(m_tabs->at(2).sort.isEmpty());
    QCOMPARE(m_tabs->at(2).query, QStringLiteral("character:*"));
}

// As its sort
void TestLibraryTabs::keepsEachTabsGroup()
{
    QVERIFY(m_tabs->add(portraits));
    QSignalSpy currentChanged(m_tabs.get(), &LibraryTabs::currentChanged);
    QSignalSpy dataChanged(m_tabs.get(), &LibraryTabs::dataChanged);
    m_tabs->setCurrent(2);
    currentChanged.clear();

    m_tabs->setCurrentGroup(QStringLiteral("year"));
    m_tabs->setCurrentGroup(QStringLiteral("year"));

    QCOMPARE(m_tabs->at(2).group, QStringLiteral("year"));
    QCOMPARE(currentChanged.size(), 0);  // what it shows was grouped that way already
    QCOMPARE(dataChanged.size(), 1);
    QVERIFY(m_tabs->at(0).group.isEmpty());
    recreateTabs();
    QCOMPARE(m_tabs->at(2).group, QStringLiteral("year"));
    QVERIFY(m_tabs->updateTab(2, QStringLiteral("Faces"), QStringLiteral("character:*")));
    QCOMPARE(m_tabs->at(2).group, QStringLiteral("year"));
    QVERIFY(m_tabs->setKind(2, Kind::Albums));
    QVERIFY(m_tabs->at(2).group.isEmpty());
}

// The Albums tab's sort from before each tab had its own goes to the album tabs without one, once.
void TestLibraryTabs::takesTheAlbumSortOfAnOlderVersion()
{
    m_tabs.reset();
    m_settings->setLibraryTabs({{QStringLiteral("Library"), QStringLiteral("media"), {}},
                                {QStringLiteral("Albums"), QStringLiteral("albums"), {}},
                                {QStringLiteral("Comics"), QStringLiteral("albums"), {}, QStringLiteral("name")}});
    m_settings->setAlbumSort(QStringLiteral("size"));

    recreateTabs();

    QVERIFY(m_tabs->at(0).sort.isEmpty());
    QCOMPARE(m_tabs->at(1).sort, QStringLiteral("size"));
    QCOMPARE(m_tabs->at(2).sort, QStringLiteral("name"));
    QCOMPARE(m_settings->albumSort(), std::nullopt);
    QCOMPARE(m_settings->libraryTabs()->at(1).sort, QStringLiteral("size"));
}

void TestLibraryTabs::tidiesATab()
{
    QVERIFY(m_tabs->update(
        0, {QStringLiteral("  Everything  "), Kind::Media, QStringLiteral("  character:* -rating:private ")}));
    QVERIFY(m_tabs->update(1, {QStringLiteral("Albums"), Kind::Albums, QStringLiteral(" category:comic ")}));

    QCOMPARE(m_tabs->at(0),
             (Tab{QStringLiteral("Everything"), Kind::Media, QStringLiteral("character:* -rating:private")}));
    QCOMPARE(m_tabs->at(1).query, QStringLiteral("category:comic"));
}

void TestLibraryTabs::tidiesAFileEditedByHand()
{
    m_tabs.reset();
    m_settings->setLibraryTabs({{QStringLiteral(""), QStringLiteral("media"), {}},
                                {QStringLiteral("Albums"), QStringLiteral("albums"), {}},
                                {QStringLiteral("More Albums"), QStringLiteral("albums"), {}},
                                {QStringLiteral("Odd"), QStringLiteral("unknown"), {}}});
    m_settings->setCurrentLibraryTab(9);

    recreateTabs();

    QCOMPARE(namesOf(*m_tabs),
             QStringList({QStringLiteral("Library"),
                          QStringLiteral("Albums"),
                          QStringLiteral("More Albums"),
                          QStringLiteral("Odd")}));
    QCOMPARE(m_tabs->at(3).kind, Kind::Media);
    QCOMPARE(m_tabs->current(), 3);  // the last one, as there is no tenth

    // What the rule asks for and is missing comes back: an album tab, a media tab
    m_settings->setLibraryTabs({{QStringLiteral("Albums"), QStringLiteral("albums"), {}}});
    recreateTabs();
    QCOMPARE(namesOf(*m_tabs), QStringList({QStringLiteral("Library"), QStringLiteral("Albums")}));
    m_settings->setLibraryTabs({{QStringLiteral("Portraits"), QStringLiteral("media"), {}}});
    recreateTabs();
    QCOMPARE(namesOf(*m_tabs), QStringList({QStringLiteral("Portraits"), QStringLiteral("Albums")}));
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

    drag(*m_tabs, 2, 0);  // Portraits, Library, Albums, Public
    QCOMPARE(m_tabs->current(), 0);
    drag(*m_tabs, 3, 0);  // Public, Portraits, Library, Albums
    QCOMPARE(m_tabs->currentName(), QStringLiteral("Portraits"));
    QVERIFY(m_tabs->remove(2));  // Library, after it: nothing changes
    QCOMPARE(m_tabs->currentName(), QStringLiteral("Portraits"));
    QVERIFY(m_tabs->remove(0));  // Public, before it: Portraits, Albums
    QCOMPARE(m_tabs->current(), 0);
    QCOMPARE(m_tabs->currentName(), QStringLiteral("Portraits"));
    QCOMPARE(currentChanged.size(), 3);  // its row changed three times

    QVERIFY(m_tabs->add(publicOnly));  // Portraits, Albums, Public
    QVERIFY(m_tabs->remove(0));        // the current one: the next takes its place
    QCOMPARE(m_tabs->currentName(), QStringLiteral("Albums"));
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
}

void TestLibraryTabs::goesToAnAlbumTabForAnAlbumSearch()
{
    QVERIFY(m_tabs->add({QStringLiteral("Comics"), Kind::Albums, QStringLiteral("category:comic")}));
    m_tabs->setCurrent(2);
    m_tabs->showAlbums();
    QCOMPARE(m_tabs->current(), 2);  // an album tab already: the search runs there

    m_tabs->setCurrent(0);
    m_tabs->showAlbums();
    QCOMPARE(m_tabs->current(), 1);  // the first album tab
}

void TestLibraryTabs::showsTheTabsAsAModel()
{
    QVERIFY(m_tabs->add(portraits));

    const QModelIndex row = m_tabs->index(2);
    QCOMPARE(m_tabs->rowCount(), 3);
    QCOMPARE(row.data(LibraryTabs::NameRole).toString(), QStringLiteral("Portraits"));
    QCOMPARE(row.data(LibraryTabs::KindRole).value<Kind>(), Kind::Media);
    QCOMPARE(row.data(LibraryTabs::QueryRole).toString(), QStringLiteral("character:*"));
    QCOMPARE(m_tabs->roleNames().value(LibraryTabs::QueryRole), QByteArray("query"));
    QCOMPARE(row.data(LibraryTabs::IconRole).toString(), QStringLiteral("folder-pictures"));
    QCOMPARE(m_tabs->index(1).data(LibraryTabs::IconRole).toString(), QStringLiteral("folder-symbolic"));
    QCOMPARE(m_tabs->roleNames().value(LibraryTabs::IconRole), QByteArray("iconName"));
}

// What the settings read and write, from QML: a new tab is a media tab, a tab keeps its kind
void TestLibraryTabs::editsTabsAsTheSettingsDo()
{
    QVERIFY(m_tabs->tabAt(5).isEmpty());
    QCOMPARE(m_tabs->tabAt(1).value(QStringLiteral("kind")).value<Kind>(), Kind::Albums);

    QCOMPARE(m_tabs->addMediaTab(QStringLiteral(" "), {}), -1);
    QCOMPARE(m_tabs->addMediaTab(QStringLiteral("Portraits"), QStringLiteral("character:*")), 2);
    QVERIFY(m_tabs->updateTab(1, QStringLiteral("My Albums"), QStringLiteral("category:comic")));
    QVERIFY(m_tabs->updateTab(0, QStringLiteral("Everything"), QStringLiteral("-rating:private")));
    QVERIFY(!m_tabs->updateTab(7, QStringLiteral("Nothing"), {}));

    QCOMPARE(m_tabs->at(2), portraits);
    QCOMPARE(m_tabs->at(1), (Tab{QStringLiteral("My Albums"), Kind::Albums, QStringLiteral("category:comic")}));
    QCOMPARE(m_tabs->tabAt(0).value(QStringLiteral("query")).toString(), QStringLiteral("-rating:private"));
}

// While a tab is dragged the others make room, and the current tab stays current; the order is saved on the drop.
void TestLibraryTabs::previewsAMoveAndSavesItOnTheDrop()
{
    QVERIFY(m_tabs->add(portraits));
    QVERIFY(m_tabs->add(publicOnly));  // Library, Albums, Portraits, Public
    m_tabs->setCurrent(2);
    const auto storedNames = [this]() {
        QStringList names;
        for (const settings::Settings::LibraryTab& tab : *m_settings->libraryTabs())
        {
            names.append(tab.name);
        }
        return names;
    };

    QVERIFY(m_tabs->startMove(3));
    QVERIFY(!m_tabs->startMove(0));  // one at a time
    m_tabs->previewMove(2);
    QCOMPARE(namesOf(*m_tabs),
             QStringList({QStringLiteral("Library"),
                          QStringLiteral("Albums"),
                          QStringLiteral("Public"),
                          QStringLiteral("Portraits")}));
    QCOMPARE(m_tabs->movingRow(), 2);
    QCOMPARE(m_tabs->currentName(), QStringLiteral("Portraits"));
    m_tabs->previewMove(0);
    QCOMPARE(storedNames(),
             QStringList({QStringLiteral("Library"),
                          QStringLiteral("Albums"),
                          QStringLiteral("Portraits"),
                          QStringLiteral("Public")}));  // not yet

    m_tabs->finishMove();

    const QStringList dropped{
        QStringLiteral("Public"), QStringLiteral("Library"), QStringLiteral("Albums"), QStringLiteral("Portraits")};
    QCOMPARE(namesOf(*m_tabs), dropped);
    QCOMPARE(storedNames(), dropped);
    QCOMPARE(m_settings->currentLibraryTab(), 3);
    QCOMPARE(m_tabs->movingRow(), -1);
}

void TestLibraryTabs::putsBackACancelledMove()
{
    QVERIFY(m_tabs->add(portraits));  // Library, Albums, Portraits
    QSignalSpy moving(m_tabs.get(), &LibraryTabs::movingChanged);

    QVERIFY(m_tabs->startMove(0));
    m_tabs->previewMove(2);
    m_tabs->cancelMove();

    QCOMPARE(namesOf(*m_tabs),
             QStringList({QStringLiteral("Library"), QStringLiteral("Albums"), QStringLiteral("Portraits")}));
    QCOMPARE(m_tabs->current(), 0);
    QCOMPARE(m_tabs->movingRow(), -1);
    QCOMPARE(moving.size(), 4);     // started, moved, back, ended
    QVERIFY(m_tabs->startMove(0));  // free again
}

}  // namespace photobook::library

QTEST_GUILESS_MAIN(photobook::library::TestLibraryTabs)

#include "TestLibraryTabs.moc"
