/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <KConfigGroup>
#include <KSharedConfig>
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
    explicit Settings(KSharedConfigPtr config);

    std::optional<int> slideshowIntervalSeconds() const;
    void setSlideshowIntervalSeconds(int intervalSeconds);

    // A word such as "date", so the config file stays readable
    std::optional<QString> slideshowOrder() const;
    void setSlideshowOrder(const QString& order);

    // The photobook-db server last connected to, and who logged in there. The login token itself is kept in
    // the system keyring, never here.
    std::optional<QUrl> serverUrl() const;
    void setServerUrl(const QUrl& serverUrl);
    std::optional<QString> serverUsername() const;
    void setServerUsername(const QString& username);

    std::optional<bool> librarySidebarVisible() const;
    void setLibrarySidebarVisible(bool visible);
    // In Kirigami grid units, so tiles scale with the system font
    std::optional<int> libraryTileSize() const;
    void setLibraryTileSize(int gridUnits);
    // The library page's tab used last, a word such as "albums"
    std::optional<QString> libraryTab() const;
    void setLibraryTab(const QString& tab);
    // Each tab can be hidden in the settings
    std::optional<bool> libraryTabShown() const;
    void setLibraryTabShown(bool shown);
    std::optional<bool> albumsTabShown() const;
    void setAlbumsTabShown(bool shown);

    // The viewer's tag pane: open or not, and the namespaces whose sections are folded
    std::optional<bool> tagPaneOpen() const;
    void setTagPaneOpen(bool open);
    std::optional<QStringList> foldedTagNamespaces() const;
    void setFoldedTagNamespaces(const QStringList& namespaceNames);

    // A word such as "name", as for the slideshow's order
    std::optional<QString> albumSort() const;
    void setAlbumSort(const QString& sort);
    // Albums with an image the user's hidden filters match are listed too
    std::optional<bool> showAlbumsWithHiddenImages() const;
    void setShowAlbumsWithHiddenImages(bool show);

    // The video player's volume (0 to 1) and speed (1 = normal), as last chosen
    std::optional<double> videoVolume() const;
    void setVideoVolume(double volume);
    std::optional<double> videoSpeed() const;
    void setVideoSpeed(double speed);
    // Every video starts without sound; the user can unmute it
    std::optional<bool> startVideosMuted() const;
    void setStartVideosMuted(bool muted);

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

    KSharedConfigPtr m_config;
};

}  // namespace photobook::settings
