/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Settings.hpp"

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
constexpr const char* showOnlyKey = "ShowOnly";
constexpr const char* leaveOutKey = "LeaveOut";
const QString tagPaneGroupName = QStringLiteral("TagPane");
constexpr const char* openKey = "Open";
constexpr const char* foldedNamespacesKey = "FoldedNamespaces";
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
    const KConfigGroup group = slideshowGroup();
    if (!group.hasKey(intervalKey))
    {
        return std::nullopt;
    }

    return group.readEntry(intervalKey, 0);
}

void Settings::setSlideshowIntervalSeconds(int intervalSeconds)
{
    writeSlideshowEntry(intervalKey, intervalSeconds);
}

std::optional<QString> Settings::slideshowOrder() const
{
    const KConfigGroup group = slideshowGroup();
    if (!group.hasKey(orderKey))
    {
        return std::nullopt;
    }

    return group.readEntry(orderKey, QString());
}

void Settings::setSlideshowOrder(const QString& order)
{
    writeSlideshowEntry(orderKey, order);
}

std::optional<QUrl> Settings::serverUrl() const
{
    const std::optional<QString> url = readServerEntry(urlKey);
    if (!url.has_value())
    {
        return std::nullopt;
    }

    return QUrl(*url);
}

void Settings::setServerUrl(const QUrl& serverUrl)
{
    writeServerEntry(urlKey, serverUrl.toString());
}

std::optional<QString> Settings::serverUsername() const
{
    return readServerEntry(usernameKey);
}

void Settings::setServerUsername(const QString& username)
{
    writeServerEntry(usernameKey, username);
}

std::optional<bool> Settings::librarySidebarVisible() const
{
    const KConfigGroup group = libraryGroup();
    if (!group.hasKey(sidebarVisibleKey))
    {
        return std::nullopt;
    }

    return group.readEntry(sidebarVisibleKey, true);
}

void Settings::setLibrarySidebarVisible(bool visible)
{
    writeLibraryEntry(sidebarVisibleKey, visible);
}

std::optional<int> Settings::libraryTileSize() const
{
    const KConfigGroup group = libraryGroup();
    if (!group.hasKey(tileSizeKey))
    {
        return std::nullopt;
    }

    return group.readEntry(tileSizeKey, 0);
}

void Settings::setLibraryTileSize(int gridUnits)
{
    writeLibraryEntry(tileSizeKey, gridUnits);
}

// [LibraryTabs] Count=2, then a group per tab: [LibraryTabs][Tab0] Name=…, Kind=…, ShowOnly=…, LeaveOut=…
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
                     tab.readEntry(showOnlyKey, QStringList()),
                     tab.readEntry(leaveOutKey, QStringList())});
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
        tab.writeEntry(showOnlyKey, tabs.at(position).showOnly);
        tab.writeEntry(leaveOutKey, tabs.at(position).leaveOut);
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
    const int position = libraryGroup().readEntry(tabKey, QString()).toInt(&isNumber);
    return isNumber ? std::optional<int>(position) : std::nullopt;
}

void Settings::setCurrentLibraryTab(int position)
{
    writeLibraryEntry(tabKey, position);
}

Settings::OldLibraryTabs Settings::oldLibraryTabs() const
{
    const KConfigGroup group = libraryGroup();
    OldLibraryTabs old;
    if (group.hasKey(tabKey) && !currentLibraryTab().has_value())
    {
        old.current = group.readEntry(tabKey, QString());
    }

    old.libraryShown = readLibraryFlag(showLibraryTabKey);
    old.albumsShown = readLibraryFlag(showAlbumsTabKey);
    return old;
}

void Settings::removeOldLibraryTabSwitches()
{
    KConfigGroup group = libraryGroup();
    group.deleteEntry(showLibraryTabKey);
    group.deleteEntry(showAlbumsTabKey);
    m_config->sync();
}

std::optional<bool> Settings::tagPaneOpen() const
{
    const KConfigGroup group = tagPaneGroup();
    if (!group.hasKey(openKey))
    {
        return std::nullopt;
    }

    return group.readEntry(openKey, true);
}

void Settings::setTagPaneOpen(bool open)
{
    writeTagPaneEntry(openKey, open);
}

std::optional<QStringList> Settings::foldedTagNamespaces() const
{
    const KConfigGroup group = tagPaneGroup();
    if (!group.hasKey(foldedNamespacesKey))
    {
        return std::nullopt;
    }

    return group.readEntry(foldedNamespacesKey, QStringList());
}

void Settings::setFoldedTagNamespaces(const QStringList& namespaceNames)
{
    writeTagPaneEntry(foldedNamespacesKey, namespaceNames);
}

std::optional<QString> Settings::albumSort() const
{
    const KConfigGroup group = albumsGroup();
    if (!group.hasKey(sortKey))
    {
        return std::nullopt;
    }

    return group.readEntry(sortKey, QString());
}

void Settings::setAlbumSort(const QString& sort)
{
    writeAlbumsEntry(sortKey, sort);
}

std::optional<bool> Settings::showAlbumsWithHiddenMedia() const
{
    const KConfigGroup group = albumsGroup();
    if (!group.hasKey(showWithHiddenMediaKey))
    {
        return std::nullopt;
    }

    return group.readEntry(showWithHiddenMediaKey, false);
}

void Settings::setShowAlbumsWithHiddenMedia(bool show)
{
    writeAlbumsEntry(showWithHiddenMediaKey, show);
}

KConfigGroup Settings::slideshowGroup() const
{
    return m_config->group(slideshowGroupName);
}

void Settings::writeSlideshowEntry(const char* key, const QVariant& value)
{
    KConfigGroup group = slideshowGroup();
    group.writeEntry(key, value);
    m_config->sync();  // saved at once, so a crash does not lose the change
}

std::optional<QString> Settings::readServerEntry(const char* key) const
{
    const KConfigGroup group = m_config->group(serverGroupName);
    if (!group.hasKey(key))
    {
        return std::nullopt;
    }

    return group.readEntry(key, QString());
}

void Settings::writeServerEntry(const char* key, const QString& value)
{
    KConfigGroup group = m_config->group(serverGroupName);
    group.writeEntry(key, value);
    m_config->sync();
}

KConfigGroup Settings::libraryGroup() const
{
    return m_config->group(libraryGroupName);
}

void Settings::writeLibraryEntry(const char* key, const QVariant& value)
{
    KConfigGroup group = libraryGroup();
    group.writeEntry(key, value);
    m_config->sync();
}

std::optional<bool> Settings::readLibraryFlag(const char* key) const
{
    const KConfigGroup group = libraryGroup();
    if (!group.hasKey(key))
    {
        return std::nullopt;
    }

    return group.readEntry(key, true);
}

std::optional<double> Settings::videoVolume() const
{
    return readVideoNumber(volumeKey);
}

void Settings::setVideoVolume(double volume)
{
    writeVideoEntry(volumeKey, volume);
}

std::optional<double> Settings::videoSpeed() const
{
    return readVideoNumber(speedKey);
}

void Settings::setVideoSpeed(double speed)
{
    writeVideoEntry(speedKey, speed);
}

std::optional<bool> Settings::startVideosMuted() const
{
    const KConfigGroup group = m_config->group(videoGroupName);
    if (!group.hasKey(startMutedKey))
    {
        return std::nullopt;
    }

    return group.readEntry(startMutedKey, false);
}

void Settings::setStartVideosMuted(bool muted)
{
    writeVideoEntry(startMutedKey, muted);
}

std::optional<QString> Settings::videoFit() const
{
    const KConfigGroup group = m_config->group(videoGroupName);
    if (!group.hasKey(fitKey))
    {
        return std::nullopt;
    }

    return group.readEntry(fitKey, QString());
}

void Settings::setVideoFit(const QString& fit)
{
    writeVideoEntry(fitKey, fit);
}

std::optional<QString> Settings::downloadFolder() const
{
    const KConfigGroup group = m_config->group(downloadGroupName);
    if (!group.hasKey(folderKey))
    {
        return std::nullopt;
    }

    return group.readEntry(folderKey, QString());
}

void Settings::setDownloadFolder(const QString& folder)
{
    KConfigGroup group = m_config->group(downloadGroupName);
    group.writeEntry(folderKey, folder);
    m_config->sync();
}

std::optional<bool> Settings::updateCheckEnabled() const
{
    return readUpdatesEntry<bool>(enabledKey);
}

void Settings::setUpdateCheckEnabled(bool enabled)
{
    writeUpdatesEntry(enabledKey, enabled);
}

std::optional<QDateTime> Settings::lastUpdateCheck() const
{
    return readUpdatesTime(lastCheckKey);
}

void Settings::setLastUpdateCheck(const QDateTime& time)
{
    writeUpdatesEntry(lastCheckKey, time.toUTC().toString(Qt::ISODate));
}

std::optional<QString> Settings::latestAppVersion() const
{
    return readUpdatesEntry<QString>(latestVersionKey);
}

std::optional<QUrl> Settings::latestAppReleaseUrl() const
{
    return readUpdatesEntry<QUrl>(releaseUrlKey);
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
    return readUpdatesEntry<QString>(dismissedVersionKey);
}

void Settings::setDismissedAppVersion(const QString& version)
{
    writeUpdatesEntry(dismissedVersionKey, version);
}

std::optional<QDateTime> Settings::lastAppUpdateNotice() const
{
    return readUpdatesTime(lastNoticeKey);
}

void Settings::setLastAppUpdateNotice(const QDateTime& time)
{
    writeUpdatesEntry(lastNoticeKey, time.toUTC().toString(Qt::ISODate));
}

std::optional<QString> Settings::dismissedServerVersion() const
{
    return readUpdatesEntry<QString>(serverDismissedVersionKey);
}

void Settings::setDismissedServerVersion(const QString& version)
{
    writeUpdatesEntry(serverDismissedVersionKey, version);
}

std::optional<QDateTime> Settings::lastServerUpdateNotice() const
{
    return readUpdatesTime(lastServerNoticeKey);
}

void Settings::setLastServerUpdateNotice(const QDateTime& time)
{
    writeUpdatesEntry(lastServerNoticeKey, time.toUTC().toString(Qt::ISODate));
}

template <typename T> std::optional<T> Settings::readUpdatesEntry(const char* key) const
{
    const KConfigGroup group = m_config->group(updatesGroupName);
    if (!group.hasKey(key))
    {
        return std::nullopt;
    }

    return group.readEntry(key, T{});
}

// Written as ISO text in UTC, which keeps the time zone; an unreadable one counts as never
std::optional<QDateTime> Settings::readUpdatesTime(const char* key) const
{
    const std::optional<QString> text = readUpdatesEntry<QString>(key);
    const QDateTime time = text ? QDateTime::fromString(*text, Qt::ISODate) : QDateTime();
    return time.isValid() ? std::optional(time.toUTC()) : std::nullopt;
}

void Settings::writeUpdatesEntry(const char* key, const QVariant& value)
{
    KConfigGroup group = m_config->group(updatesGroupName);
    group.writeEntry(key, value);
    m_config->sync();
}

std::optional<double> Settings::readVideoNumber(const char* key) const
{
    const KConfigGroup group = m_config->group(videoGroupName);
    if (!group.hasKey(key))
    {
        return std::nullopt;
    }

    return group.readEntry(key, 0.0);
}

void Settings::writeVideoEntry(const char* key, const QVariant& value)
{
    KConfigGroup group = m_config->group(videoGroupName);
    group.writeEntry(key, value);
    m_config->sync();
}

KConfigGroup Settings::tagPaneGroup() const
{
    return m_config->group(tagPaneGroupName);
}

void Settings::writeTagPaneEntry(const char* key, const QVariant& value)
{
    KConfigGroup group = tagPaneGroup();
    group.writeEntry(key, value);
    m_config->sync();
}

KConfigGroup Settings::albumsGroup() const
{
    return m_config->group(albumsGroupName);
}

void Settings::writeAlbumsEntry(const char* key, const QVariant& value)
{
    KConfigGroup group = albumsGroup();
    group.writeEntry(key, value);
    m_config->sync();
}

}  // namespace photobook::settings
