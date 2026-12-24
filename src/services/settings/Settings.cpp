/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Settings.hpp"

#include <KConfigGroup>
#include <QVariant>

namespace
{

// As in the config file: a renamed key would lose the user's value.
const QString slideshowGroupName = QStringLiteral("Slideshow");
constexpr const char* intervalKey = "IntervalSeconds";
constexpr const char* orderKey = "Order";
const QString serverGroupName = QStringLiteral("Server");
constexpr const char* urlKey = "Url";
constexpr const char* usernameKey = "Username";
const QString libraryGroupName = QStringLiteral("Library");
constexpr const char* sidebarVisibleKey = "SidebarVisible";
constexpr const char* tileSizeKey = "TileSize";
constexpr const char* tabKey = "Tab";
constexpr const char* showLibraryTabKey = "ShowLibraryTab";
constexpr const char* showAlbumsTabKey = "ShowAlbumsTab";
const QString libraryTabsGroupName = QStringLiteral("LibraryTabs");
constexpr const char* countKey = "Count";
constexpr const char* nameKey = "Name";
constexpr const char* kindKey = "Kind";
constexpr const char* queryKey = "Query";
constexpr const char* tabSortKey = "Sort";
constexpr const char* tabGroupKey = "Group";
const QString tagPaneGroupName = QStringLiteral("TagPane");
const QString albumTagPaneGroupName = QStringLiteral("AlbumTagPane");
constexpr const char* openKey = "Open";
constexpr const char* foldedNamespacesKey = "FoldedNamespaces";
const QString sidebarWidthsGroupName = QStringLiteral("SidebarWidths");
constexpr const char* librarySidebarKey = "Library";
constexpr const char* tagPaneSidebarKey = "TagPane";
constexpr const char* settingsPageSidebarKey = "SettingsPage";
const QString albumsGroupName = QStringLiteral("Albums");
constexpr const char* sortKey = "Sort";
constexpr const char* showWithHiddenMediaKey = "ShowWithHiddenMedia";
const QString videoGroupName = QStringLiteral("Video");
constexpr const char* volumeKey = "Volume";
constexpr const char* speedKey = "Speed";
constexpr const char* startMutedKey = "StartMuted";
constexpr const char* fitKey = "Fit";

const QString downloadGroupName = QStringLiteral("Download");
constexpr const char* folderKey = "Folder";

const QString updatesGroupName = QStringLiteral("Updates");
constexpr const char* enabledKey = "Enabled";
constexpr const char* lastCheckKey = "LastCheck";
constexpr const char* latestVersionKey = "LatestVersion";
constexpr const char* releaseUrlKey = "ReleaseUrl";
constexpr const char* dismissedVersionKey = "DismissedVersion";
constexpr const char* lastNoticeKey = "LastNotice";
constexpr const char* serverDismissedVersionKey = "ServerDismissedVersion";
constexpr const char* lastServerNoticeKey = "LastServerNotice";

QString groupNameOf(photobook::settings::Settings::TagPane pane)
{
    return pane == photobook::settings::Settings::TagPane::Album ? albumTagPaneGroupName : tagPaneGroupName;
}

const char* keyOf(photobook::settings::Settings::Sidebar sidebar)
{
    using Sidebar = photobook::settings::Settings::Sidebar;
    switch (sidebar)
    {
    case Sidebar::TagPane:
        return tagPaneSidebarKey;
    case Sidebar::SettingsPage:
        return settingsPageSidebarKey;
    case Sidebar::Library:
        break;
    }

    return librarySidebarKey;
}

}  // namespace

namespace photobook::settings
{

Settings::Settings()
    : m_config(KSharedConfig::openConfig())
{}

Settings::Settings(const QString& configFilePath)
    : m_config(KSharedConfig::openConfig(configFilePath, KConfig::SimpleConfig))
{}

std::optional<int> Settings::slideshowIntervalSeconds() const
{
    return read<int>(slideshowGroupName, intervalKey);
}

void Settings::setSlideshowIntervalSeconds(int intervalSeconds)
{
    write(slideshowGroupName, intervalKey, intervalSeconds);
}

std::optional<QString> Settings::slideshowOrder() const
{
    return read<QString>(slideshowGroupName, orderKey);
}

void Settings::setSlideshowOrder(const QString& order)
{
    write(slideshowGroupName, orderKey, order);
}

std::optional<QUrl> Settings::serverUrl() const
{
    const std::optional<QString> url = read<QString>(serverGroupName, urlKey);
    return url.has_value() ? std::optional(QUrl(*url)) : std::nullopt;
}

void Settings::setServerUrl(const QUrl& serverUrl)
{
    write(serverGroupName, urlKey, serverUrl.toString());
}

std::optional<QString> Settings::serverUsername() const
{
    return read<QString>(serverGroupName, usernameKey);
}

void Settings::setServerUsername(const QString& username)
{
    write(serverGroupName, usernameKey, username);
}

std::optional<bool> Settings::librarySidebarVisible() const
{
    return read<bool>(libraryGroupName, sidebarVisibleKey);
}

void Settings::setLibrarySidebarVisible(bool visible)
{
    write(libraryGroupName, sidebarVisibleKey, visible);
}

std::optional<int> Settings::libraryTileSize() const
{
    return read<int>(libraryGroupName, tileSizeKey);
}

void Settings::setLibraryTileSize(int gridUnits)
{
    write(libraryGroupName, tileSizeKey, gridUnits);
}

// [LibraryTabs] Count=2, then a group per tab: [LibraryTabs][Tab0] Name=…, Kind=…, Query=…, Sort=…, Group=…
std::optional<QList<Settings::LibraryTab>> Settings::libraryTabs() const
{
    const KConfigGroup group = m_config->group(libraryTabsGroupName);
    if (!group.hasKey(countKey))
    {
        return std::nullopt;
    }

    QList<LibraryTab> tabs;
    const int count = group.readEntry(countKey, 0);
    for (int position = 0; position < count; ++position)
    {
        const KConfigGroup tab = group.group(QStringLiteral("Tab%1").arg(position));
        tabs.append({tab.readEntry(nameKey, QString()),
                     tab.readEntry(kindKey, QString()),
                     tab.readEntry(queryKey, QString()),
                     tab.readEntry(tabSortKey, QString()),
                     tab.readEntry(tabGroupKey, QString())});
    }

    return tabs;
}

void Settings::setLibraryTabs(const QList<LibraryTab>& tabs)
{
    KConfigGroup group = m_config->group(libraryTabsGroupName);
    const int countBefore = group.readEntry(countKey, 0);
    group.writeEntry(countKey, static_cast<int>(tabs.size()));
    for (int position = 0; position < tabs.size(); ++position)
    {
        KConfigGroup tab = group.group(QStringLiteral("Tab%1").arg(position));
        tab.writeEntry(nameKey, tabs.at(position).name);
        tab.writeEntry(kindKey, tabs.at(position).kind);
        tab.writeEntry(queryKey, tabs.at(position).query);
        tab.writeEntry(tabSortKey, tabs.at(position).sort);
        tab.writeEntry(tabGroupKey, tabs.at(position).group);
    }

    for (int position = static_cast<int>(tabs.size()); position < countBefore; ++position)
    {
        group.deleteGroup(QStringLiteral("Tab%1").arg(position));
    }

    m_config->sync();
}

std::optional<int> Settings::currentLibraryTab() const
{
    bool isNumber = false;
    const int position = read<QString>(libraryGroupName, tabKey).value_or(QString()).toInt(&isNumber);
    return isNumber ? std::optional<int>(position) : std::nullopt;
}

void Settings::setCurrentLibraryTab(int position)
{
    write(libraryGroupName, tabKey, position);
}

std::optional<QString> Settings::oldLibraryTab() const
{
    return currentLibraryTab().has_value() ? std::nullopt : read<QString>(libraryGroupName, tabKey);
}

void Settings::removeOldLibraryTabSwitches()
{
    KConfigGroup group = m_config->group(libraryGroupName);
    group.deleteEntry(showLibraryTabKey);
    group.deleteEntry(showAlbumsTabKey);
    m_config->sync();
}

std::optional<bool> Settings::tagPaneOpen(TagPane pane) const
{
    return read<bool>(groupNameOf(pane), openKey);
}

void Settings::setTagPaneOpen(TagPane pane, bool open)
{
    write(groupNameOf(pane), openKey, open);
}

std::optional<QStringList> Settings::foldedTagNamespaces(TagPane pane) const
{
    return read<QStringList>(groupNameOf(pane), foldedNamespacesKey);
}

void Settings::setFoldedTagNamespaces(TagPane pane, const QStringList& namespaceNames)
{
    write(groupNameOf(pane), foldedNamespacesKey, namespaceNames);
}

std::optional<double> Settings::sidebarWidth(Sidebar sidebar) const
{
    return read<double>(sidebarWidthsGroupName, keyOf(sidebar));
}

void Settings::setSidebarWidth(Sidebar sidebar, double gridUnits)
{
    write(sidebarWidthsGroupName, keyOf(sidebar), gridUnits);
}

std::optional<QString> Settings::albumSort() const
{
    return read<QString>(albumsGroupName, sortKey);
}

void Settings::setAlbumSort(const QString& sort)
{
    write(albumsGroupName, sortKey, sort);
}

void Settings::removeAlbumSort()
{
    KConfigGroup group = m_config->group(albumsGroupName);
    if (group.hasKey(sortKey))
    {
        group.deleteEntry(sortKey);
        m_config->sync();
    }
}

void Settings::removeShowAlbumsWithHiddenMedia()
{
    KConfigGroup group = m_config->group(albumsGroupName);
    if (group.hasKey(showWithHiddenMediaKey))
    {
        group.deleteEntry(showWithHiddenMediaKey);
        m_config->sync();
    }
}

std::optional<double> Settings::videoVolume() const
{
    return read<double>(videoGroupName, volumeKey);
}

void Settings::setVideoVolume(double volume)
{
    write(videoGroupName, volumeKey, volume);
}

std::optional<double> Settings::videoSpeed() const
{
    return read<double>(videoGroupName, speedKey);
}

void Settings::setVideoSpeed(double speed)
{
    write(videoGroupName, speedKey, speed);
}

std::optional<bool> Settings::startVideosMuted() const
{
    return read<bool>(videoGroupName, startMutedKey);
}

void Settings::setStartVideosMuted(bool muted)
{
    write(videoGroupName, startMutedKey, muted);
}

std::optional<QString> Settings::videoFit() const
{
    return read<QString>(videoGroupName, fitKey);
}

void Settings::setVideoFit(const QString& fit)
{
    write(videoGroupName, fitKey, fit);
}

std::optional<QString> Settings::downloadFolder() const
{
    return read<QString>(downloadGroupName, folderKey);
}

void Settings::setDownloadFolder(const QString& folder)
{
    write(downloadGroupName, folderKey, folder);
}

std::optional<bool> Settings::updateCheckEnabled() const
{
    return read<bool>(updatesGroupName, enabledKey);
}

void Settings::setUpdateCheckEnabled(bool enabled)
{
    write(updatesGroupName, enabledKey, enabled);
}

std::optional<QDateTime> Settings::lastUpdateCheck() const
{
    return readTime(updatesGroupName, lastCheckKey);
}

void Settings::setLastUpdateCheck(const QDateTime& time)
{
    writeTime(updatesGroupName, lastCheckKey, time);
}

std::optional<QString> Settings::latestAppVersion() const
{
    return read<QString>(updatesGroupName, latestVersionKey);
}

std::optional<QUrl> Settings::latestAppReleaseUrl() const
{
    return read<QUrl>(updatesGroupName, releaseUrlKey);
}

void Settings::setLatestAppRelease(const QString& version, const QUrl& releaseUrl)
{
    KConfigGroup group = m_config->group(updatesGroupName);
    group.writeEntry(latestVersionKey, version);
    group.writeEntry(releaseUrlKey, releaseUrl);
    m_config->sync();
}

std::optional<QString> Settings::dismissedAppVersion() const
{
    return read<QString>(updatesGroupName, dismissedVersionKey);
}

void Settings::setDismissedAppVersion(const QString& version)
{
    write(updatesGroupName, dismissedVersionKey, version);
}

std::optional<QDateTime> Settings::lastAppUpdateNotice() const
{
    return readTime(updatesGroupName, lastNoticeKey);
}

void Settings::setLastAppUpdateNotice(const QDateTime& time)
{
    writeTime(updatesGroupName, lastNoticeKey, time);
}

std::optional<QString> Settings::dismissedServerVersion() const
{
    return read<QString>(updatesGroupName, serverDismissedVersionKey);
}

void Settings::setDismissedServerVersion(const QString& version)
{
    write(updatesGroupName, serverDismissedVersionKey, version);
}

std::optional<QDateTime> Settings::lastServerUpdateNotice() const
{
    return readTime(updatesGroupName, lastServerNoticeKey);
}

void Settings::setLastServerUpdateNotice(const QDateTime& time)
{
    writeTime(updatesGroupName, lastServerNoticeKey, time);
}

template <typename T> std::optional<T> Settings::read(const QString& groupName, const char* key) const
{
    const KConfigGroup group = m_config->group(groupName);
    return group.hasKey(key) ? std::optional<T>(group.readEntry(key, T{})) : std::nullopt;
}

void Settings::write(const QString& groupName, const char* key, const QVariant& value)
{
    KConfigGroup group = m_config->group(groupName);
    group.writeEntry(key, value);
    m_config->sync();  // saved at once, so a crash does not lose the change
}

// As ISO text in UTC, which keeps the time zone; an unreadable one counts as never
std::optional<QDateTime> Settings::readTime(const QString& groupName, const char* key) const
{
    const QDateTime time = QDateTime::fromString(read<QString>(groupName, key).value_or(QString()), Qt::ISODate);
    return time.isValid() ? std::optional(time) : std::nullopt;
}

void Settings::writeTime(const QString& groupName, const char* key, const QDateTime& time)
{
    write(groupName, key, time.toUTC().toString(Qt::ISODate));
}

}  // namespace photobook::settings
