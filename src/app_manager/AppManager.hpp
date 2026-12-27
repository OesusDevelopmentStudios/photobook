/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>
#include <optional>

#include <QObject>
#include <QUrl>
#include <QtQmlIntegration/qqmlintegration.h>

#include "AlbumEditor.hpp"
#include "Albums.hpp"
#include "ApiTypes.hpp"
#include "BulkAlbumEditor.hpp"
#include "BulkTagEditor.hpp"
#include "Connection.hpp"
#include "Downloader.hpp"
#include "Library.hpp"
#include "LibraryView.hpp"
#include "MediaActions.hpp"
#include "Namespaces.hpp"
#include "Navigator.hpp"
#include "NetworkAccess.hpp"
#include "NewAlbumForm.hpp"
#include "SearchSuggestions.hpp"
#include "ServerUpdateNotice.hpp"
#include "Settings.hpp"
#include "SidebarWidth.hpp"
#include "Slideshow.hpp"
#include "TabContent.hpp"
#include "TabQueryCheck.hpp"
#include "TagEditor.hpp"
#include "TagPaneLayout.hpp"
#include "UpdateCheck.hpp"
#include "UploadTagEditor.hpp"
#include "Uploader.hpp"
#include "Variants.hpp"
#include "VideoPlayer.hpp"
#include "ViewTransform.hpp"
#include "Viewer.hpp"
#include "WebMediaFetcher.hpp"

namespace photobook::app_manager
{

// Creates the services through their factories and makes them available to QML, and connects what one does to the
// others.
class AppManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in main.cpp")

    Q_PROPERTY(photobook::viewer::Viewer* viewer READ viewer CONSTANT)
    Q_PROPERTY(photobook::viewer::ViewTransform* viewTransform READ viewTransform CONSTANT)
    Q_PROPERTY(photobook::viewer::Navigator* navigator READ navigator CONSTANT)
    Q_PROPERTY(photobook::viewer::Slideshow* slideshow READ slideshow CONSTANT)
    Q_PROPERTY(photobook::video_player::VideoPlayer* videoPlayer READ videoPlayer CONSTANT)
    Q_PROPERTY(photobook::connection::Connection* connection READ connection CONSTANT)
    Q_PROPERTY(photobook::library::Library* library READ library CONSTANT)
    Q_PROPERTY(photobook::library::Albums* albums READ albums CONSTANT)
    // One album's media in its order: for the viewer stepping through an album, and the Album Overview
    Q_PROPERTY(photobook::library::Library* albumMedia READ albumMedia CONSTANT)
    // Of the library item in the viewer
    Q_PROPERTY(photobook::library::Variants* variants READ variants CONSTANT)
    Q_PROPERTY(photobook::library::LibraryView* libraryView READ libraryView CONSTANT)
    Q_PROPERTY(photobook::tag_editor::TagEditor* tagEditor READ tagEditor CONSTANT)
    Q_PROPERTY(photobook::tag_editor::AlbumEditor* albumEditor READ albumEditor CONSTANT)  // of the Album Overview
    // The window of a new album, for the album fields of the editors
    Q_PROPERTY(photobook::tag_editor::NewAlbumForm* newAlbumForm READ newAlbumForm CONSTANT)
    // The album tabs' search field: the albums' own tags
    Q_PROPERTY(photobook::tag_editor::SearchSuggestions* albumSearchSuggestions READ albumSearchSuggestions CONSTANT)
    Q_PROPERTY(photobook::tag_editor::TagPaneLayout* tagPaneLayout READ tagPaneLayout CONSTANT)
    Q_PROPERTY(photobook::tag_editor::TagPaneLayout* albumTagPaneLayout READ albumTagPaneLayout CONSTANT)
    // Of the library's tabs, of the two tag panes, and of the Settings page
    Q_PROPERTY(photobook::settings::SidebarWidth* librarySidebarWidth READ librarySidebarWidth CONSTANT)
    Q_PROPERTY(photobook::settings::SidebarWidth* tagPaneWidth READ tagPaneWidth CONSTANT)
    Q_PROPERTY(photobook::settings::SidebarWidth* settingsSidebarWidth READ settingsSidebarWidth CONSTANT)
    Q_PROPERTY(photobook::tag_editor::BulkTagEditor* bulkTagEditor READ bulkTagEditor CONSTANT)
    Q_PROPERTY(photobook::tag_editor::BulkAlbumEditor* bulkAlbumEditor READ bulkAlbumEditor CONSTANT)
    Q_PROPERTY(photobook::tag_editor::UploadTagEditor* uploadTagEditor READ uploadTagEditor CONSTANT)
    Q_PROPERTY(photobook::tag_editor::SearchSuggestions* searchSuggestions READ searchSuggestions CONSTANT)
    // Settings: a library tab's query, before it is kept, and its own suggestions: a tag taken there stays there
    Q_PROPERTY(photobook::library::TabQueryCheck* tabQueryCheck READ tabQueryCheck CONSTANT)
    Q_PROPERTY(photobook::tag_editor::SearchSuggestions* tabQuerySuggestions READ tabQuerySuggestions CONSTANT)
    Q_PROPERTY(photobook::media_actions::MediaActions* mediaActions READ mediaActions CONSTANT)
    Q_PROPERTY(photobook::uploader::Uploader* uploader READ uploader CONSTANT)
    Q_PROPERTY(photobook::downloader::Downloader* downloader READ downloader CONSTANT)
    Q_PROPERTY(photobook::updates::UpdateCheck* updateCheck READ updateCheck CONSTANT)
    Q_PROPERTY(photobook::updates::ServerUpdateNotice* serverUpdateNotice READ serverUpdateNotice CONSTANT)
    // Also the name of the app's icon; the development app has its own
    Q_PROPERTY(QString applicationId READ applicationId CONSTANT)
    // "Photobook", or "Photobook Dev" for the development app
    Q_PROPERTY(QString applicationName READ applicationName CONSTANT)

public:
    explicit AppManager(QObject* parent = nullptr);
    ~AppManager() override;

    viewer::Viewer* viewer() const;
    viewer::ViewTransform* viewTransform() const;
    viewer::Navigator* navigator() const;
    viewer::Slideshow* slideshow() const;
    video_player::VideoPlayer* videoPlayer() const;
    connection::Connection* connection() const;
    library::Library* library() const;
    library::Albums* albums() const;
    library::Library* albumMedia() const;
    library::Variants* variants() const;
    library::LibraryView* libraryView() const;
    tag_editor::TagEditor* tagEditor() const;
    tag_editor::AlbumEditor* albumEditor() const;
    tag_editor::NewAlbumForm* newAlbumForm() const;
    tag_editor::SearchSuggestions* albumSearchSuggestions() const;
    tag_editor::TagPaneLayout* tagPaneLayout() const;
    tag_editor::TagPaneLayout* albumTagPaneLayout() const;
    settings::SidebarWidth* librarySidebarWidth() const;
    settings::SidebarWidth* tagPaneWidth() const;
    settings::SidebarWidth* settingsSidebarWidth() const;
    tag_editor::BulkTagEditor* bulkTagEditor() const;
    tag_editor::BulkAlbumEditor* bulkAlbumEditor() const;
    tag_editor::UploadTagEditor* uploadTagEditor() const;
    tag_editor::SearchSuggestions* searchSuggestions() const;
    library::TabQueryCheck* tabQueryCheck() const;
    tag_editor::SearchSuggestions* tabQuerySuggestions() const;
    media_actions::MediaActions* mediaActions() const;
    uploader::Uploader* uploader() const;
    downloader::Downloader* downloader() const;
    updates::UpdateCheck* updateCheck() const;
    updates::ServerUpdateNotice* serverUpdateNotice() const;
    QString applicationId() const;
    QString applicationName() const;

    // For the QML engine: images it loads from the server get the login token, and are cached on disk.
    QQmlNetworkAccessManagerFactory* networkAccessFactory() const;

    Q_INVOKABLE void openFile(const QUrl& fileUrl);
    Q_INVOKABLE void openFolder(const QUrl& folderUrl);
    // The first that can be read (see Navigator::openDropped); gives how many could not be.
    Q_INVOKABLE int openDropped(const QList<QUrl>& urls);
    // Dropped web media still loading, e.g. when the viewer is left
    Q_INVOKABLE void stopLoadingDropped();
    Q_INVOKABLE void openLibraryMedia(int row);
    // Shows the album's first item once it has arrived (albumOpened()); next and previous follow the album's order.
    Q_INVOKABLE void openAlbum(int row);
    // Its media in albumMedia, itself in albumEditor, for the Album Overview; the viewer is not opened.
    Q_INVOKABLE void openAlbumOverview(const QString& albumName);
    // The viewer, at that row of albumMedia, stepping through the album
    Q_INVOKABLE void openAlbumMedia(int row);
    Q_INVOKABLE int currentLibraryMediaId() const;  // the viewer's; -1 for a local file or none
    // Into the upload list; a folder without its subfolders
    Q_INVOKABLE void uploadCurrentMedia();
    Q_INVOKABLE void uploadCurrentFolder();
    Q_INVOKABLE void copyCurrentMedia();
    // To a share target, by its plugin's name; MediaActions::shareReady() follows
    Q_INVOKABLE void shareCurrentMedia(const QString& target);
    // A library item's only when the server runs on this computer
    Q_INVOKABLE void openCurrentMediaFolder();
    Q_INVOKABLE void saveCurrentRotation();
    // A row of a list (the library, or albumMedia)
    Q_INVOKABLE void copyLibraryMedia(photobook::library::Library* list, int row);
    Q_INVOKABLE void openLibraryMediaFolder(photobook::library::Library* list, int row);
    // Videos only: photos are copied instead
    Q_INVOKABLE void downloadCurrentMedia(const QUrl& folder);
    // With a selection, its videos
    Q_INVOKABLE void downloadLibraryMedia(photobook::library::Library* list, int row, const QUrl& folder);
    // The library item on screen, on the server; the viewer then shows another variant of it, else the next item
    // (nothingLeftToShow() if none)
    Q_INVOKABLE void deleteCurrentMedia();
    // The local file on screen; the viewer then shows the next one of the folder (nothingLeftToShow() if none)
    Q_INVOKABLE void trashCurrentFile();

Q_SIGNALS:
    void albumOpened();  // its first item is on screen: the viewer can be shown
    void albumNotOpened(const QString& message);
    void nothingLeftToShow();  // the viewer's item was deleted or trashed, and there is no other to show
    void deleteFailed(const QString& message);
    void linkFailed(const QString& message);

private:
    void showLibraryMedia(int row);
    void showLibraryItem(const std::optional<server_client::Media>& media);
    void placeVariants(const QList<int>& mediaIds, const QList<int>& askWith);
    // An item changed on the server: the same in all lists
    void replaceInLists(const server_client::Media& media);
    // Its tags again, e.g. after an album it is in was renamed
    void reloadMediaOnScreen();
    void updateMediaOnScreen(const server_client::Media& media);  // does nothing if another item is on screen
    void albumLoadSettled();
    void reloadAlbums();  // the list, and the one in the Album Overview
    void openFolderOf(const server_client::Media& media);
    void checkCurrentRotation();  // whether it can be saved, once the image on screen is turned

    // Each service after those it uses: created after them, destroyed before them
    std::unique_ptr<settings::Settings> m_settings;
    std::unique_ptr<viewer::Viewer> m_viewer;
    std::unique_ptr<viewer::ViewTransform> m_viewTransform;
    std::unique_ptr<local_media::WebMediaFetcher> m_webMediaFetcher;
    std::unique_ptr<viewer::Navigator> m_navigator;
    std::unique_ptr<viewer::Slideshow> m_slideshow;
    std::unique_ptr<connection::Connection> m_connection;
    std::unique_ptr<library::Library> m_library;
    std::unique_ptr<library::Albums> m_albums;
    std::unique_ptr<library::Library> m_albumMedia;
    library::Library* m_browsedLibrary = nullptr;  // whose item the viewer shows: m_library or m_albumMedia
    bool m_openingAlbum = false;                   // until its first item is shown
    std::unique_ptr<library::Variants> m_variants;
    std::unique_ptr<library::LibraryView> m_libraryView;
    std::unique_ptr<library::TabContent> m_tabContent;
    std::unique_ptr<tag_editor::Namespaces> m_namespaces;
    std::unique_ptr<tag_editor::TagEditor> m_tagEditor;
    std::unique_ptr<tag_editor::Namespaces> m_albumNamespaces;
    std::unique_ptr<tag_editor::AlbumEditor> m_albumEditor;
    std::unique_ptr<tag_editor::NewAlbumForm> m_newAlbumForm;
    std::unique_ptr<tag_editor::SearchSuggestions> m_albumSearchSuggestions;
    std::unique_ptr<tag_editor::TagPaneLayout> m_tagPaneLayout;
    std::unique_ptr<tag_editor::TagPaneLayout> m_albumTagPaneLayout;
    std::unique_ptr<settings::SidebarWidth> m_librarySidebarWidth;
    std::unique_ptr<settings::SidebarWidth> m_tagPaneWidth;
    std::unique_ptr<settings::SidebarWidth> m_settingsSidebarWidth;
    std::unique_ptr<tag_editor::BulkTagEditor> m_bulkTagEditor;
    std::unique_ptr<tag_editor::BulkAlbumEditor> m_bulkAlbumEditor;
    std::unique_ptr<tag_editor::UploadTagEditor> m_uploadTagEditor;
    std::unique_ptr<uploader::Uploader> m_uploader;
    std::unique_ptr<tag_editor::SearchSuggestions> m_searchSuggestions;
    std::unique_ptr<library::TabQueryCheck> m_tabQueryCheck;
    std::unique_ptr<tag_editor::SearchSuggestions> m_tabQuerySuggestions;
    std::unique_ptr<media_actions::MediaActions> m_mediaActions;
    std::unique_ptr<video_player::VideoPlayer> m_videoPlayer;
    std::unique_ptr<downloader::Downloader> m_downloader;
    std::unique_ptr<updates::UpdateCheck> m_updateCheck;
    std::unique_ptr<updates::ServerUpdateNotice> m_serverUpdateNotice;
    std::optional<server_client::Media> m_libraryMediaOnScreen;  // none while a local file is shown
    std::shared_ptr<connection::ServerCredentials> m_serverCredentials;
    std::unique_ptr<QQmlNetworkAccessManagerFactory> m_networkAccessFactory;
};

}  // namespace photobook::app_manager
