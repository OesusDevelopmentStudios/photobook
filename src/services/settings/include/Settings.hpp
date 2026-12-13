/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <KConfigGroup>
#include <KSharedConfig>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace photobook::settings
{

// Getters return nothing for values never stored, so each user of a setting decides its default. Changes are
// saved at once.
class Settings
{
public:
    Settings();                                        // the application's config file, ~/.config/photobookrc
    explicit Settings(const QString& configFilePath);  // a file of its own, e.g. for a test

    std::optional<int> slideshowIntervalSeconds() const;
    void setSlideshowIntervalSeconds(int intervalSeconds);

    // A word such as "date", so the config file stays readable
    std::optional<QString> slideshowOrder() const;
    void setSlideshowOrder(const QString& order);

    // The login token is kept in the system keyring, never here.
    std::optional<QUrl> serverUrl() const;
    void setServerUrl(const QUrl& serverUrl);
    std::optional<QString> serverUsername() const;
    void setServerUsername(const QString& username);

    std::optional<bool> librarySidebarVisible() const;
    void setLibrarySidebarVisible(bool visible);
    // In Kirigami grid units, so tiles scale with the system font
    std::optional<int> libraryTileSize() const;
    void setLibraryTileSize(int gridUnits);

    // A tab of the library page as stored: the kind a word, "media" (a grid, with its rules) or "albums"
    struct LibraryTab
    {
        QString name;
        QString kind;
        QString query;  // a media tab's filter, in the search syntax
        bool operator==(const LibraryTab&) const = default;
    };

    // In their order; nothing if never stored
    std::optional<QList<LibraryTab>> libraryTabs() const;
    void setLibraryTabs(const QList<LibraryTab>& tabs);
    // The current tab's position among them; nothing if none is stored as a number
    std::optional<int> currentLibraryTab() const;
    void setCurrentLibraryTab(int position);

    // Whether the server's hidden filters were made part of a tab's filter: done once, at the first login
    bool hiddenFiltersCarriedOver() const;
    void setHiddenFiltersCarriedOver();

    // Before the tabs: the tab used last, a word ("library" or "albums"); read once to make the tabs. The two switches
    // that showed or hid them are removed then; the current tab's key stays, holding a position from now on.
    std::optional<QString> oldLibraryTab() const;
    void removeOldLibraryTabSwitches();

    std::optional<bool> tagPaneOpen() const;
    void setTagPaneOpen(bool open);
    std::optional<QStringList> foldedTagNamespaces() const;
    void setFoldedTagNamespaces(const QStringList& namespaceNames);

    // A word such as "name"
    std::optional<QString> albumSort() const;
    void setAlbumSort(const QString& sort);
    // The Albums tab's switch "Show albums with hidden items" of the app before the library tabs
    void removeShowAlbumsWithHiddenMedia();

    // The video player's volume (0 to 1) and speed (1 = normal), as last chosen
    std::optional<double> videoVolume() const;
    void setVideoVolume(double volume);
    std::optional<double> videoSpeed() const;
    void setVideoSpeed(double speed);
    std::optional<bool> startVideosMuted() const;
    void setStartVideosMuted(bool muted);
    // How a video fits the view: a word such as "fill"
    std::optional<QString> videoFit() const;
    void setVideoFit(const QString& fit);

    // The folder the last download went to
    std::optional<QString> downloadFolder() const;
    void setDownloadFolder(const QString& folder);

    // The app's own update check, on unless turned off
    std::optional<bool> updateCheckEnabled() const;
    void setUpdateCheckEnabled(bool enabled);
    // The last check, answered or not (UTC), and the latest release it named
    std::optional<QDateTime> lastUpdateCheck() const;
    void setLastUpdateCheck(const QDateTime& time);
    std::optional<QString> latestAppVersion() const;
    std::optional<QUrl> latestAppReleaseUrl() const;
    void setLatestAppRelease(const QString& version, const QUrl& releaseUrl);
    // The newer version whose notice the user dismissed, and when a notice was last shown (UTC)
    std::optional<QString> dismissedAppVersion() const;
    void setDismissedAppVersion(const QString& version);
    std::optional<QDateTime> lastAppUpdateNotice() const;
    void setLastAppUpdateNotice(const QDateTime& time);
    // Likewise for the server's update, which the server's own check finds
    std::optional<QString> dismissedServerVersion() const;
    void setDismissedServerVersion(const QString& version);
    std::optional<QDateTime> lastServerUpdateNotice() const;
    void setLastServerUpdateNotice(const QDateTime& time);

private:
    KConfigGroup slideshowGroup() const;
    void writeSlideshowEntry(const char* key, const QVariant& value);
    std::optional<QString> readServerEntry(const char* key) const;
    void writeServerEntry(const char* key, const QString& value);
    KConfigGroup libraryGroup() const;
    void writeLibraryEntry(const char* key, const QVariant& value);
    std::optional<bool> readLibraryFlag(const char* key) const;
    KConfigGroup tagPaneGroup() const;
    void writeTagPaneEntry(const char* key, const QVariant& value);
    KConfigGroup albumsGroup() const;
    void writeAlbumsEntry(const char* key, const QVariant& value);
    std::optional<double> readVideoNumber(const char* key) const;
    void writeVideoEntry(const char* key, const QVariant& value);
    template <typename T> std::optional<T> readUpdatesEntry(const char* key) const;
    std::optional<QDateTime> readUpdatesTime(const char* key) const;
    void writeUpdatesEntry(const char* key, const QVariant& value);

    KSharedConfigPtr m_config;
};

}  // namespace photobook::settings
