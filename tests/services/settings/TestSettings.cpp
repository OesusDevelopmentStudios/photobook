/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KConfig>
#include <KConfigGroup>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

#include "Settings.hpp"

namespace photobook::settings
{

// Each test uses its own temporary config file, never the user's real settings.
class TestSettings : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void returnsNothingForValuesNeverStored();
    void keepsValuesAfterRestart();
    void writesReadableConfigFile();
    void readsAndRemovesTheOldTabSwitches();
    void forgetsTabsNoLongerThere();
    void removesTheOldAlbumSort();
    void removesTheOldHiddenAlbumsSwitch();

private:
    QString configFilePath() const;

    std::unique_ptr<QTemporaryDir> m_folder;
};

void TestSettings::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
}

void TestSettings::returnsNothingForValuesNeverStored()
{
    const auto settings = std::make_unique<Settings>(configFilePath());

    QCOMPARE(settings->slideshowIntervalSeconds(), std::nullopt);
    QCOMPARE(settings->slideshowOrder(), std::nullopt);
    QCOMPARE(settings->serverUrl(), std::nullopt);
    QCOMPARE(settings->serverUsername(), std::nullopt);
    QCOMPARE(settings->librarySidebarVisible(), std::nullopt);
    QCOMPARE(settings->libraryTileSize(), std::nullopt);
    QCOMPARE(settings->libraryTabs(), std::nullopt);
    QCOMPARE(settings->currentLibraryTab(), std::nullopt);
    QCOMPARE(settings->tagPaneOpen(Settings::TagPane::Media), std::nullopt);
    QCOMPARE(settings->foldedTagNamespaces(Settings::TagPane::Media), std::nullopt);
    QCOMPARE(settings->sidebarWidth(Settings::Sidebar::Library), std::nullopt);
    QCOMPARE(settings->albumSort(), std::nullopt);
    QCOMPARE(settings->videoVolume(), std::nullopt);
    QCOMPARE(settings->videoSpeed(), std::nullopt);
    QCOMPARE(settings->startVideosMuted(), std::nullopt);
    QCOMPARE(settings->videoFit(), std::nullopt);
    QCOMPARE(settings->downloadFolder(), std::nullopt);
    QCOMPARE(settings->updateCheckEnabled(), std::nullopt);
    QCOMPARE(settings->lastUpdateCheck(), std::nullopt);
    QCOMPARE(settings->latestAppVersion(), std::nullopt);
    QCOMPARE(settings->latestAppReleaseUrl(), std::nullopt);
    QCOMPARE(settings->dismissedAppVersion(), std::nullopt);
    QCOMPARE(settings->lastAppUpdateNotice(), std::nullopt);
    QCOMPARE(settings->dismissedServerVersion(), std::nullopt);
    QCOMPARE(settings->lastServerUpdateNotice(), std::nullopt);
}

void TestSettings::keepsValuesAfterRestart()
{
    {
        const auto settings = std::make_unique<Settings>(configFilePath());
        settings->setSlideshowIntervalSeconds(12);
        settings->setSlideshowOrder(QStringLiteral("date"));
        settings->setServerUrl(QUrl(QStringLiteral("https://photos.example.org")));
        settings->setServerUsername(QStringLiteral("restrictedUser"));
        settings->setLibrarySidebarVisible(false);
        settings->setLibraryTileSize(14);
        settings->setLibraryTabs({{QStringLiteral("Library"),
                                   QStringLiteral("media"),
                                   QStringLiteral("-rating:private"),
                                   QStringLiteral("oldest_first"),
                                   QStringLiteral("month")},
                                  {QStringLiteral("Albums"), QStringLiteral("albums"), {}}});
        settings->setCurrentLibraryTab(1);
        settings->setTagPaneOpen(Settings::TagPane::Media, false);
        settings->setFoldedTagNamespaces(Settings::TagPane::Media, {QStringLiteral("general"), QStringLiteral("meta")});
        settings->setAlbumSort(QStringLiteral("size"));
        settings->setVideoVolume(0.35);
        settings->setVideoSpeed(1.5);
        settings->setStartVideosMuted(true);
        settings->setVideoFit(QStringLiteral("fill"));
        settings->setDownloadFolder(QStringLiteral("/home/restrictedUser/Videos"));
        settings->setUpdateCheckEnabled(false);
        settings->setLastUpdateCheck(QDateTime(QDate(2026, 12, 4), QTime(13, 30), QTimeZone(3600)));
        settings->setLatestAppRelease(QStringLiteral("0.3.1"), QUrl(QStringLiteral("https://github.com/x/v0.3.1")));
        settings->setDismissedAppVersion(QStringLiteral("0.3.1"));
        settings->setLastAppUpdateNotice(QDateTime(QDate(2026, 12, 3), QTime(8, 0), QTimeZone::UTC));
        settings->setDismissedServerVersion(QStringLiteral("0.3.2"));
        settings->setLastServerUpdateNotice(QDateTime(QDate(2026, 12, 2), QTime(9, 0), QTimeZone::UTC));
    }

    const auto settingsAfterRestart = std::make_unique<Settings>(configFilePath());

    QCOMPARE(settingsAfterRestart->slideshowIntervalSeconds(), 12);
    QCOMPARE(settingsAfterRestart->slideshowOrder(), QStringLiteral("date"));
    QCOMPARE(settingsAfterRestart->serverUrl(), QUrl(QStringLiteral("https://photos.example.org")));
    QCOMPARE(settingsAfterRestart->serverUsername(), QStringLiteral("restrictedUser"));
    QCOMPARE(settingsAfterRestart->librarySidebarVisible(), false);
    QCOMPARE(settingsAfterRestart->libraryTileSize(), 14);
    QCOMPARE(settingsAfterRestart->libraryTabs(),
             (QList<Settings::LibraryTab>{{QStringLiteral("Library"),
                                           QStringLiteral("media"),
                                           QStringLiteral("-rating:private"),
                                           QStringLiteral("oldest_first"),
                                           QStringLiteral("month")},
                                          {QStringLiteral("Albums"), QStringLiteral("albums"), {}}}));
    QCOMPARE(settingsAfterRestart->currentLibraryTab(), 1);
    QCOMPARE(settingsAfterRestart->tagPaneOpen(Settings::TagPane::Media), false);
    QCOMPARE(settingsAfterRestart->foldedTagNamespaces(Settings::TagPane::Media),
             QStringList({QStringLiteral("general"), QStringLiteral("meta")}));
    QCOMPARE(settingsAfterRestart->albumSort(), QStringLiteral("size"));
    QCOMPARE(settingsAfterRestart->videoVolume(), 0.35);
    QCOMPARE(settingsAfterRestart->videoSpeed(), 1.5);
    QCOMPARE(settingsAfterRestart->startVideosMuted(), true);
    QCOMPARE(settingsAfterRestart->videoFit(), QStringLiteral("fill"));
    QCOMPARE(settingsAfterRestart->downloadFolder(), QStringLiteral("/home/restrictedUser/Videos"));
    QCOMPARE(settingsAfterRestart->updateCheckEnabled(), false);
    QCOMPARE(settingsAfterRestart->lastUpdateCheck(), QDateTime(QDate(2026, 12, 4), QTime(12, 30), QTimeZone::UTC));
    QCOMPARE(settingsAfterRestart->lastUpdateCheck()->timeSpec(), Qt::UTC);  // the same moment, in UTC
    QCOMPARE(settingsAfterRestart->latestAppVersion(), QStringLiteral("0.3.1"));
    QCOMPARE(settingsAfterRestart->latestAppReleaseUrl(), QUrl(QStringLiteral("https://github.com/x/v0.3.1")));
    QCOMPARE(settingsAfterRestart->dismissedAppVersion(), QStringLiteral("0.3.1"));
    QCOMPARE(settingsAfterRestart->lastAppUpdateNotice(), QDateTime(QDate(2026, 12, 3), QTime(8, 0), QTimeZone::UTC));
    QCOMPARE(settingsAfterRestart->dismissedServerVersion(), QStringLiteral("0.3.2"));
    QCOMPARE(settingsAfterRestart->lastServerUpdateNotice(),
             QDateTime(QDate(2026, 12, 2), QTime(9, 0), QTimeZone::UTC));
}

// Group and key names must not change, or users lose their settings with an update.
void TestSettings::writesReadableConfigFile()
{
    const auto settings = std::make_unique<Settings>(configFilePath());
    settings->setSlideshowIntervalSeconds(7);
    settings->setSlideshowOrder(QStringLiteral("random"));
    settings->setServerUrl(QUrl(QStringLiteral("http://raspberrypi.local:8737")));
    settings->setServerUsername(QStringLiteral("restrictedUser"));
    settings->setLibrarySidebarVisible(false);
    settings->setLibraryTileSize(12);
    settings->setLibraryTabs({{QStringLiteral("Portraits"),
                               QStringLiteral("media"),
                               QStringLiteral("(character:*|author:sample_artist) -rating:private"),
                               QStringLiteral("newest_first"),
                               QStringLiteral("year")}});
    settings->setCurrentLibraryTab(0);
    settings->setTagPaneOpen(Settings::TagPane::Media, false);
    settings->setFoldedTagNamespaces(Settings::TagPane::Media, {QStringLiteral("general")});
    settings->setAlbumSort(QStringLiteral("name"));
    settings->setVideoVolume(0.5);
    settings->setVideoSpeed(2);
    settings->setStartVideosMuted(true);
    settings->setVideoFit(QStringLiteral("actual_size"));
    settings->setDownloadFolder(QStringLiteral("/home/restrictedUser/Videos"));
    settings->setUpdateCheckEnabled(false);
    settings->setLastUpdateCheck(QDateTime(QDate(2026, 12, 4), QTime(14, 30), QTimeZone(3600)));
    settings->setLatestAppRelease(QStringLiteral("0.3.1"), QUrl(QStringLiteral("https://github.com/x/v0.3.1")));
    settings->setDismissedAppVersion(QStringLiteral("0.3.1"));
    settings->setLastAppUpdateNotice(QDateTime(QDate(2026, 12, 3), QTime(8, 0), QTimeZone::UTC));
    settings->setDismissedServerVersion(QStringLiteral("0.3.2"));
    settings->setLastServerUpdateNotice(QDateTime(QDate(2026, 12, 2), QTime(9, 0), QTimeZone::UTC));

    const KConfig configFile(configFilePath(), KConfig::SimpleConfig);
    const KConfigGroup slideshowGroup = configFile.group(QStringLiteral("Slideshow"));
    const KConfigGroup serverGroup = configFile.group(QStringLiteral("Server"));
    const KConfigGroup libraryGroup = configFile.group(QStringLiteral("Library"));
    const KConfigGroup tabsGroup = configFile.group(QStringLiteral("LibraryTabs"));
    const KConfigGroup firstTab = tabsGroup.group(QStringLiteral("Tab0"));
    const KConfigGroup albumsGroup = configFile.group(QStringLiteral("Albums"));
    const KConfigGroup tagPaneGroup = configFile.group(QStringLiteral("TagPane"));
    const KConfigGroup videoGroup = configFile.group(QStringLiteral("Video"));
    const KConfigGroup downloadGroup = configFile.group(QStringLiteral("Download"));
    const KConfigGroup updatesGroup = configFile.group(QStringLiteral("Updates"));

    QCOMPARE(slideshowGroup.readEntry("IntervalSeconds", 0), 7);
    QCOMPARE(slideshowGroup.readEntry("Order", QString()), QStringLiteral("random"));
    QCOMPARE(serverGroup.readEntry("Url", QString()), QStringLiteral("http://raspberrypi.local:8737"));
    QCOMPARE(serverGroup.readEntry("Username", QString()), QStringLiteral("restrictedUser"));
    QCOMPARE(libraryGroup.readEntry("SidebarVisible", QString()), QStringLiteral("false"));
    QCOMPARE(libraryGroup.readEntry("TileSize", 0), 12);
    QCOMPARE(libraryGroup.readEntry("Tab", QString()), QStringLiteral("0"));
    QCOMPARE(tabsGroup.readEntry("Count", QString()), QStringLiteral("1"));
    QCOMPARE(firstTab.readEntry("Name", QString()), QStringLiteral("Portraits"));
    QCOMPARE(firstTab.readEntry("Kind", QString()), QStringLiteral("media"));
    QCOMPARE(firstTab.readEntry("Query", QString()),
             QStringLiteral("(character:*|author:sample_artist) -rating:private"));
    QCOMPARE(firstTab.readEntry("Sort", QString()), QStringLiteral("newest_first"));
    QCOMPARE(firstTab.readEntry("Group", QString()), QStringLiteral("year"));
    QCOMPARE(albumsGroup.readEntry("Sort", QString()), QStringLiteral("name"));
    QCOMPARE(tagPaneGroup.readEntry("Open", QString()), QStringLiteral("false"));
    QCOMPARE(tagPaneGroup.readEntry("FoldedNamespaces", QString()), QStringLiteral("general"));
    QCOMPARE(videoGroup.readEntry("Volume", QString()), QStringLiteral("0.5"));
    QCOMPARE(videoGroup.readEntry("Speed", QString()), QStringLiteral("2"));
    QCOMPARE(videoGroup.readEntry("StartMuted", QString()), QStringLiteral("true"));
    QCOMPARE(videoGroup.readEntry("Fit", QString()), QStringLiteral("actual_size"));
    QCOMPARE(downloadGroup.readEntry("Folder", QString()), QStringLiteral("/home/restrictedUser/Videos"));
    QCOMPARE(updatesGroup.readEntry("Enabled", QString()), QStringLiteral("false"));
    QCOMPARE(updatesGroup.readEntry("LastCheck", QString()), QStringLiteral("2026-12-04T13:30:00Z"));
    QCOMPARE(updatesGroup.readEntry("LatestVersion", QString()), QStringLiteral("0.3.1"));
    QCOMPARE(updatesGroup.readEntry("ReleaseUrl", QString()), QStringLiteral("https://github.com/x/v0.3.1"));
    QCOMPARE(updatesGroup.readEntry("DismissedVersion", QString()), QStringLiteral("0.3.1"));
    QCOMPARE(updatesGroup.readEntry("LastNotice", QString()), QStringLiteral("2026-12-03T08:00:00Z"));
    QCOMPARE(updatesGroup.readEntry("ServerDismissedVersion", QString()), QStringLiteral("0.3.2"));
    QCOMPARE(updatesGroup.readEntry("LastServerNotice", QString()), QStringLiteral("2026-12-02T09:00:00Z"));
    QVERIFY(!serverGroup.keyList().contains(QStringLiteral("Token")));  // the token belongs in the keyring
}

// Before the tabs: the tab used last as a word, and two switches. Read once, then the switches go.
void TestSettings::readsAndRemovesTheOldTabSwitches()
{
    {
        KConfig configFile(configFilePath(), KConfig::SimpleConfig);
        KConfigGroup library = configFile.group(QStringLiteral("Library"));
        library.writeEntry("Tab", QStringLiteral("albums"));
        library.writeEntry("ShowLibraryTab", false);
        library.writeEntry("ShowAlbumsTab", true);
    }
    const auto settings = std::make_unique<Settings>(configFilePath());

    QCOMPARE(settings->oldLibraryTab(), QStringLiteral("albums"));
    QCOMPARE(settings->currentLibraryTab(), std::nullopt);  // a word, not a position

    settings->removeOldLibraryTabSwitches();
    settings->setCurrentLibraryTab(1);

    QCOMPARE(Settings(configFilePath()).oldLibraryTab(), std::nullopt);
    const KConfig configFile(configFilePath(), KConfig::SimpleConfig);
    QCOMPARE(configFile.group(QStringLiteral("Library")).keyList(), QStringList{QStringLiteral("Tab")});
}

// The Albums tab's "Show albums with hidden items" of the app before the library tabs: removed, nothing else
void TestSettings::removesTheOldHiddenAlbumsSwitch()
{
    {
        KConfig configFile(configFilePath(), KConfig::SimpleConfig);
        KConfigGroup albums = configFile.group(QStringLiteral("Albums"));
        albums.writeEntry("ShowWithHiddenMedia", true);
        albums.writeEntry("Sort", QStringLiteral("size"));
    }

    Settings(configFilePath()).removeShowAlbumsWithHiddenMedia();

    const KConfig configFile(configFilePath(), KConfig::SimpleConfig);
    QCOMPARE(configFile.group(QStringLiteral("Albums")).keyList(), QStringList{QStringLiteral("Sort")});
}

void TestSettings::removesTheOldAlbumSort()
{
    Settings(configFilePath()).setAlbumSort(QStringLiteral("size"));

    Settings(configFilePath()).removeAlbumSort();

    QCOMPARE(Settings(configFilePath()).albumSort(), std::nullopt);
}

// Fewer tabs than before: the groups of those gone do not linger in the file
void TestSettings::forgetsTabsNoLongerThere()
{
    const auto settings = std::make_unique<Settings>(configFilePath());
    settings->setLibraryTabs({{QStringLiteral("Library"), QStringLiteral("media"), {}},
                              {QStringLiteral("Albums"), QStringLiteral("albums"), {}}});

    settings->setLibraryTabs({{QStringLiteral("Library"), QStringLiteral("media"), {}}});

    const KConfig configFile(configFilePath(), KConfig::SimpleConfig);
    QCOMPARE(configFile.group(QStringLiteral("LibraryTabs")).groupList(), QStringList{QStringLiteral("Tab0")});
    QCOMPARE(Settings(configFilePath()).libraryTabs()->size(), 1);
}

QString TestSettings::configFilePath() const
{
    return m_folder->filePath(QStringLiteral("photobookrc"));
}

}  // namespace photobook::settings

QTEST_GUILESS_MAIN(photobook::settings::TestSettings)

#include "TestSettings.moc"
