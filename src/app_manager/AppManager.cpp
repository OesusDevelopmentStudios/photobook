/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "app_manager/AppManager.hpp"

#include <memory>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMetaObject>
#include <QStandardPaths>

#include "AlbumEditor.hpp"
#include "Albums.hpp"
#include "BulkAlbumEditor.hpp"
#include "BulkTagEditor.hpp"
#include "ConnectionFactory.hpp"
#include "Library.hpp"
#include "LibraryView.hpp"
#include "LocalMediaFactory.hpp"
#include "MediaActionsFactory.hpp"
#include "Navigator.hpp"
#include "NewAlbumForm.hpp"
#include "SearchSuggestions.hpp"
#include "SidebarWidth.hpp"
#include "Slideshow.hpp"
#include "TagEditor.hpp"
#include "TagPaneLayout.hpp"
#include "UploadTagEditor.hpp"
#include "VideoPlayerFactory.hpp"
#include "ViewTransform.hpp"
#include "Viewer.hpp"
#include "utils/AppIdentity.hpp"

namespace
{

using photobook::server_client::TakenAtSource;
using photobook::video_player::VideoPlayer;
using photobook::viewer::Viewer;
using photobook::viewer::ViewTransform;

Viewer::TakenAtSource takenAtSourceFor(TakenAtSource source)
{
    switch (source)
    {
    case TakenAtSource::Exif:
    case TakenAtSource::Container:
        return Viewer::TakenAtSource::Taken;
    case TakenAtSource::FileMtime:
        return Viewer::TakenAtSource::FileDate;
    case TakenAtSource::ImportTime:
        break;
    }

    return Viewer::TakenAtSource::ImportTime;
}

ViewTransform::FitMode fitModeOf(VideoPlayer::VideoFit fit)
{
    switch (fit)
    {
    case VideoPlayer::VideoFit::ActualSize:
        return ViewTransform::FitMode::ActualSize;
    case VideoPlayer::VideoFit::Fill:
        return ViewTransform::FitMode::Fill;
    case VideoPlayer::VideoFit::Fit:
        break;
    }

    return ViewTransform::FitMode::Fit;
}

Viewer::MediaDetails detailsOf(const photobook::server_client::Media& media)
{
    Viewer::MediaDetails details;
    details.fileName = media.originalFilename;
    details.displaySize = QSize(media.width, media.height);
    details.mimeType = media.mimeType;
    details.fileSize = media.fileSize;
    details.takenAt = media.takenAt;
    details.takenAtSource = takenAtSourceFor(media.takenAtSource);
    details.cameraMake = media.cameraMake;
    details.cameraModel = media.cameraModel;
    details.software = media.software;
    details.importedAt = media.importedAt;
    details.location = media.storagePath;
    details.video = media.mediaKind == photobook::server_client::MediaKind::Video;
    return details;
}

}  // namespace

namespace photobook::app_manager
{

AppManager::AppManager(QObject* parent)
    : QObject(parent)
    , m_settings(std::make_unique<settings::Settings>())
    , m_viewer(std::make_unique<viewer::Viewer>(local_media::createMediaLoader()))
    , m_viewTransform(std::make_unique<viewer::ViewTransform>())
    , m_webMediaFetcher(std::make_unique<local_media::WebMediaFetcher>(
          QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/dropped")))
    , m_navigator(std::make_unique<viewer::Navigator>(
          local_media::createFolderScanner(local_media::createMediaLoader()), m_webMediaFetcher.get()))
    , m_slideshow(std::make_unique<viewer::Slideshow>(m_navigator.get(), m_settings.get()))
    , m_connection(connection::createConnection(m_settings.get()))
    , m_library(std::make_unique<library::Library>(m_connection.get()))
    , m_albums(std::make_unique<library::Albums>(m_connection.get(), m_settings.get()))
    , m_albumMedia(std::make_unique<library::Library>(m_connection.get(), library::Library::Content::Album))
    , m_variants(std::make_unique<library::Variants>(m_connection.get()))
    , m_libraryView(std::make_unique<library::LibraryView>(m_settings.get()))
    , m_tabContent(std::make_unique<library::TabContent>(m_libraryView->tabs(), m_library.get(), m_albums.get()))
    , m_namespaces(std::make_unique<tag_editor::Namespaces>(m_connection.get()))
    , m_tagEditor(std::make_unique<tag_editor::TagEditor>(m_connection.get(), m_namespaces.get()))
    , m_albumNamespaces(
          std::make_unique<tag_editor::Namespaces>(m_connection.get(), tag_editor::Namespaces::Kind::Albums))
    , m_albumEditor(
          std::make_unique<tag_editor::AlbumEditor>(m_connection.get(), m_albumNamespaces.get(), m_namespaces.get()))
    , m_newAlbumForm(std::make_unique<tag_editor::NewAlbumForm>(m_connection.get(), m_albumNamespaces.get()))
    , m_albumSearchSuggestions(
          std::make_unique<tag_editor::SearchSuggestions>(m_connection.get(), m_albumNamespaces.get()))
    , m_tagPaneLayout(
          std::make_unique<tag_editor::TagPaneLayout>(m_settings.get(), tag_editor::TagPaneLayout::Pane::Media))
    , m_albumTagPaneLayout(
          std::make_unique<tag_editor::TagPaneLayout>(m_settings.get(), tag_editor::TagPaneLayout::Pane::Album))
    , m_librarySidebarWidth(
          std::make_unique<settings::SidebarWidth>(m_settings.get(), settings::SidebarWidth::Sidebar::Library))
    , m_tagPaneWidth(
          std::make_unique<settings::SidebarWidth>(m_settings.get(), settings::SidebarWidth::Sidebar::TagPane))
    , m_settingsSidebarWidth(
          std::make_unique<settings::SidebarWidth>(m_settings.get(), settings::SidebarWidth::Sidebar::SettingsPage))
    , m_bulkTagEditor(std::make_unique<tag_editor::BulkTagEditor>(m_connection.get(), m_namespaces.get()))
    , m_bulkAlbumEditor(std::make_unique<tag_editor::BulkAlbumEditor>(
          m_connection.get(), m_albumNamespaces.get(), m_namespaces.get()))
    , m_uploadTagEditor(std::make_unique<tag_editor::UploadTagEditor>(m_connection.get(), m_namespaces.get()))
    , m_uploader(std::make_unique<uploader::Uploader>(
          m_connection.get(), m_uploadTagEditor.get(), local_media::createTrash(), m_webMediaFetcher.get()))
    , m_searchSuggestions(std::make_unique<tag_editor::SearchSuggestions>(m_connection.get(), m_namespaces.get()))
    , m_tabQueryCheck(std::make_unique<library::TabQueryCheck>(m_connection.get()))
    , m_tabQuerySuggestions(std::make_unique<tag_editor::SearchSuggestions>(m_connection.get(), m_namespaces.get()))
    , m_mediaActions(media_actions::createMediaActions(m_connection.get()))
    , m_videoPlayer(video_player::createVideoPlayer(m_connection.get(), m_settings.get()))
    , m_downloader(std::make_unique<downloader::Downloader>(m_connection.get(), m_settings.get()))
    , m_updateCheck(std::make_unique<updates::UpdateCheck>(m_settings.get(), QCoreApplication::applicationVersion()))
    , m_serverUpdateNotice(std::make_unique<updates::ServerUpdateNotice>(m_settings.get()))
    , m_serverCredentials(std::make_shared<connection::ServerCredentials>())
    , m_networkAccessFactory(connection::createNetworkAccessFactory(
          m_serverCredentials,
          QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/server")))
{
    m_webMediaFetcher->emptyFolder();
    m_updateCheck->start();
    connect(m_connection.get(), &connection::Connection::serverChanged, this, [this]() {
        m_serverUpdateNotice->offer(m_connection->serverUpdateVersion(),
                                    m_connection->serverUpdateSameLine(),
                                    m_connection->serverUpdatePageUrl());
    });
    connect(m_navigator.get(), &viewer::Navigator::fileRequested, m_viewer.get(), &viewer::Viewer::openFile);
    connect(m_navigator.get(), &viewer::Navigator::webMediaLoading, this, [this](const QString& fileName) {
        m_tagEditor->setMedia(std::nullopt);
        m_variants->setMedia(std::nullopt);
        m_libraryMediaOnScreen.reset();
        m_videoPlayer->close();
        m_viewer->showLoading(fileName);
    });
    connect(m_navigator.get(), &viewer::Navigator::webMediaFailed, m_viewer.get(), &viewer::Viewer::showFailure);
    connect(m_navigator.get(), &viewer::Navigator::nothingLeftToShow, this, &AppManager::nothingLeftToShow);
    connect(m_mediaActions.get(),
            &media_actions::MediaActions::movedToTrash,
            m_navigator.get(),
            &viewer::Navigator::removeFile);

    // An album's order or content changed: its cover and count may have too; a removed item keeps its other tags.
    connect(m_albumMedia.get(), &library::Library::changingAlbumChanged, this, [this]() {
        if (!m_albumMedia->isChangingAlbum())
        {
            reloadAlbums();
        }
    });
    connect(m_albumMedia.get(),
            &library::Library::removedFromAlbum,
            this,
            [this](const QList<server_client::Media>& media) {
                for (const server_client::Media& item : media)
                {
                    replaceInLists(item);
                    updateMediaOnScreen(item);  // the viewer is under the overview its album tag led to
                }
            });

    // With another tag, its items' tags changed: the open album follows it, the other lists load again.
    connect(m_albumEditor.get(),
            &tag_editor::AlbumEditor::saved,
            this,
            [this](const QString& oldTag, const server_client::Album& album) {
                m_albums->reload();
                if (album.tag == oldTag)
                {
                    return;
                }

                if (m_albumMedia->albumName() == oldTag)
                {
                    m_albumMedia->openAlbum(album.tag);
                }

                m_library->reload();
                reloadMediaOnScreen();
            });

    // What is deleted from one list goes from the other too, and from the albums' counts and covers.
    for (const auto& [from, to] :
         {std::pair{m_library.get(), m_albumMedia.get()}, std::pair{m_albumMedia.get(), m_library.get()}})
    {
        connect(
            from,
            &library::Library::mediaDeleted,
            this,
            [this, to](const QList<int>& mediaIds, const QList<QList<int>>& variants) {
                to->takeDeleted(mediaIds, variants);
                if (mediaIds.contains(currentLibraryMediaId()))
                {
                    m_navigator->returnToRow();  // it was in no list, e.g. an unlinked variant the search does not find
                }

                reloadAlbums();
            });
        connect(from, &library::Library::deleteFailed, this, &AppManager::deleteFailed);
        connect(from, &library::Library::linkFailed, this, &AppManager::linkFailed);
        connect(
            from, &library::Library::regrouped, this, [this](const QList<int>& mediaIds, const QList<int>& askWith) {
                placeVariants(mediaIds, askWith);
                if (mediaIds.contains(currentLibraryMediaId()))
                {
                    m_variants->reload();  // the viewer is under the page they were linked on
                }
            });
    }

    connect(m_navigator.get(), &viewer::Navigator::libraryMediaRequested, this, &AppManager::showLibraryMedia);

    // A variant is shown without a step: it need not be in the list the viewer steps through.
    connect(m_variants.get(), &library::Variants::chosen, this, [this](const server_client::Media& media) {
        showLibraryItem(media);
        m_navigator->continueFrom(media.id);
    });
    connect(m_variants.get(), &library::Variants::deleteFailed, this, &AppManager::deleteFailed);
    connect(m_variants.get(), &library::Variants::regrouped, this, &AppManager::placeVariants);
    for (library::Library* list : {m_library.get(), m_albumMedia.get()})
    {
        connect(list, &library::Library::variantsPlaced, this, [this]() {
            m_navigator->continueFrom(currentLibraryMediaId());
        });
    }

    // Only library media have tags to edit. Runs after the viewer has opened the file, so it knows a video.
    connect(m_navigator.get(), &viewer::Navigator::fileRequested, this, [this](const QString& filePath) {
        m_tagEditor->setMedia(std::nullopt);
        m_variants->setMedia(std::nullopt);
        m_libraryMediaOnScreen.reset();
        if (m_viewer->isVideo())
        {
            m_videoPlayer->openLocalVideo(filePath);
        }
        else
        {
            m_videoPlayer->close();
        }
    });

    // The first page's rows arrive just after loading ends: their count is known once the event loop runs.
    connect(m_albumMedia.get(),
            &library::Library::loadingChanged,
            this,
            &AppManager::albumLoadSettled,
            Qt::QueuedConnection);

    connect(m_library.get(), &library::Library::selectionChanged, this, [this]() {
        m_bulkTagEditor->setMedia(m_library->selectedMedia());
    });
    connect(m_bulkTagEditor.get(),
            &tag_editor::BulkTagEditor::mediaUpdated,
            m_library.get(),
            &library::Library::replaceMedia);
    connect(m_albums.get(), &library::Albums::selectionChanged, this, [this]() {
        m_bulkAlbumEditor->setAlbums(m_albums->selectedAlbums());
    });
    connect(m_bulkAlbumEditor.get(),
            &tag_editor::BulkAlbumEditor::albumsUpdated,
            m_albums.get(),
            &library::Albums::replaceAlbums);

    connect(m_uploader.get(), &uploader::Uploader::finished, m_library.get(), &library::Library::reload);
    // Uploads go on in the background, also while an album tab is shown; it reloads itself when shown.
    connect(m_uploader.get(), &uploader::Uploader::finished, this, &AppManager::reloadAlbums);

    connect(m_tagEditor.get(), &tag_editor::TagEditor::saved, this, [this](const server_client::Media& media) {
        replaceInLists(media);
        m_libraryMediaOnScreen = media;  // a tag that forms the path may have moved its file
        m_viewer->updateDetails(detailsOf(media));
        m_albumEditor->refresh();  // its rating may be the album's
    });

    // Before the view shows the new image, unturned
    connect(m_viewer.get(),
            &viewer::Viewer::currentMediaChanged,
            m_mediaActions.get(),
            &media_actions::MediaActions::forgetRotationCheck);
    connect(m_viewTransform.get(), &viewer::ViewTransform::transformChanged, this, &AppManager::checkCurrentRotation);

    // The rotation is saved into the file, so the view must stop turning it
    connect(m_mediaActions.get(),
            &media_actions::MediaActions::rotationSaved,
            m_viewer.get(),
            &viewer::Viewer::reloadImage);
    // The new revision is a new address for the file and its thumbnail.
    connect(m_mediaActions.get(),
            &media_actions::MediaActions::libraryRotationSaved,
            this,
            [this](const server_client::Media& media) {
                replaceInLists(media);
                const server_client::ServerClient* client = m_connection->loggedInClient();
                if (m_libraryMediaOnScreen.has_value() && m_libraryMediaOnScreen->id == media.id && client != nullptr)
                {
                    m_libraryMediaOnScreen = media;
                    m_viewer->openServerMedia(client->fileUrl(media), detailsOf(media));
                }
            });

    // Images shrink to fit; videos fit as the player says.
    connect(m_viewer.get(), &viewer::Viewer::currentMediaChanged, m_viewTransform.get(), [this]() {
        m_viewTransform->showMedia(m_viewer->mediaDisplaySize(),
                                   m_viewer->isVideo() ? fitModeOf(m_videoPlayer->fit())
                                                       : viewer::ViewTransform::FitMode::ShrinkToFit);
    });
    connect(m_videoPlayer.get(), &video_player::VideoPlayer::fitChanged, m_viewTransform.get(), [this]() {
        if (m_viewer->isVideo())
        {
            m_viewTransform->setFitMode(fitModeOf(m_videoPlayer->fit()));
        }
    });

    connect(m_connection.get(), &connection::Connection::stateChanged, this, [this]() {
        m_serverCredentials->setLogin(QUrl(m_connection->serverAddress()), m_connection->token());
    });

    m_connection->restoreLogin();
}

AppManager::~AppManager() = default;

viewer::Viewer* AppManager::viewer() const
{
    return m_viewer.get();
}

viewer::ViewTransform* AppManager::viewTransform() const
{
    return m_viewTransform.get();
}

viewer::Navigator* AppManager::navigator() const
{
    return m_navigator.get();
}

viewer::Slideshow* AppManager::slideshow() const
{
    return m_slideshow.get();
}

video_player::VideoPlayer* AppManager::videoPlayer() const
{
    return m_videoPlayer.get();
}

connection::Connection* AppManager::connection() const
{
    return m_connection.get();
}

library::Library* AppManager::library() const
{
    return m_library.get();
}

library::Albums* AppManager::albums() const
{
    return m_albums.get();
}

library::Library* AppManager::albumMedia() const
{
    return m_albumMedia.get();
}

library::Variants* AppManager::variants() const
{
    return m_variants.get();
}

library::LibraryView* AppManager::libraryView() const
{
    return m_libraryView.get();
}

tag_editor::TagEditor* AppManager::tagEditor() const
{
    return m_tagEditor.get();
}

tag_editor::AlbumEditor* AppManager::albumEditor() const
{
    return m_albumEditor.get();
}

tag_editor::NewAlbumForm* AppManager::newAlbumForm() const
{
    return m_newAlbumForm.get();
}

tag_editor::SearchSuggestions* AppManager::albumSearchSuggestions() const
{
    return m_albumSearchSuggestions.get();
}

tag_editor::TagPaneLayout* AppManager::tagPaneLayout() const
{
    return m_tagPaneLayout.get();
}

tag_editor::TagPaneLayout* AppManager::albumTagPaneLayout() const
{
    return m_albumTagPaneLayout.get();
}

settings::SidebarWidth* AppManager::librarySidebarWidth() const
{
    return m_librarySidebarWidth.get();
}

settings::SidebarWidth* AppManager::tagPaneWidth() const
{
    return m_tagPaneWidth.get();
}

settings::SidebarWidth* AppManager::settingsSidebarWidth() const
{
    return m_settingsSidebarWidth.get();
}

tag_editor::BulkTagEditor* AppManager::bulkTagEditor() const
{
    return m_bulkTagEditor.get();
}

tag_editor::BulkAlbumEditor* AppManager::bulkAlbumEditor() const
{
    return m_bulkAlbumEditor.get();
}

tag_editor::UploadTagEditor* AppManager::uploadTagEditor() const
{
    return m_uploadTagEditor.get();
}

tag_editor::SearchSuggestions* AppManager::searchSuggestions() const
{
    return m_searchSuggestions.get();
}

library::TabQueryCheck* AppManager::tabQueryCheck() const
{
    return m_tabQueryCheck.get();
}

tag_editor::SearchSuggestions* AppManager::tabQuerySuggestions() const
{
    return m_tabQuerySuggestions.get();
}

media_actions::MediaActions* AppManager::mediaActions() const
{
    return m_mediaActions.get();
}

uploader::Uploader* AppManager::uploader() const
{
    return m_uploader.get();
}

downloader::Downloader* AppManager::downloader() const
{
    return m_downloader.get();
}

updates::UpdateCheck* AppManager::updateCheck() const
{
    return m_updateCheck.get();
}

updates::ServerUpdateNotice* AppManager::serverUpdateNotice() const
{
    return m_serverUpdateNotice.get();
}

QString AppManager::applicationId() const
{
    return utils::applicationId;
}

QString AppManager::applicationName() const
{
    return QGuiApplication::applicationDisplayName();  // set from the app's KAboutData
}

QQmlNetworkAccessManagerFactory* AppManager::networkAccessFactory() const
{
    return m_networkAccessFactory.get();
}

void AppManager::openFile(const QUrl& fileUrl)
{
    m_navigator->openFile(fileUrl.toLocalFile());
}

void AppManager::openFolder(const QUrl& folderUrl)
{
    m_navigator->openFolder(folderUrl.toLocalFile());
}

int AppManager::openDropped(const QList<QUrl>& urls)
{
    return m_navigator->openDropped(urls);
}

void AppManager::stopLoadingDropped()
{
    m_navigator->stopLoadingWebMedia();
    m_viewer->stopLoading();
}

void AppManager::openLibraryMedia(int row)
{
    m_openingAlbum = false;
    m_browsedLibrary = m_library.get();
    m_navigator->openLibraryMedia(m_library.get(), row);
}

void AppManager::openAlbum(int row)
{
    const std::optional<server_client::Album> album = m_albums->albumAt(row);
    if (!album.has_value())
    {
        return;
    }

    m_openingAlbum = true;
    m_albumMedia->openAlbum(album->tag);
}

void AppManager::openAlbumOverview(const QString& albumName)
{
    m_openingAlbum = false;
    m_albumMedia->openAlbum(albumName);
    m_albumEditor->openAlbum(albumName);
}

void AppManager::reloadAlbums()
{
    m_albums->reload();
    m_albumEditor->refresh();
}

void AppManager::openAlbumMedia(int row)
{
    m_openingAlbum = false;
    m_browsedLibrary = m_albumMedia.get();
    m_navigator->openLibraryMedia(m_albumMedia.get(), row);
}

void AppManager::reloadMediaOnScreen()
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (!m_libraryMediaOnScreen.has_value() || client == nullptr)
    {
        return;
    }

    client->media(m_libraryMediaOnScreen->id)
        .then(this, [this](const server_client::Result<server_client::Media>& media) {
            if (media.has_value())
            {
                updateMediaOnScreen(*media);
            }
        });
}

void AppManager::updateMediaOnScreen(const server_client::Media& media)
{
    if (media.id == currentLibraryMediaId())
    {
        m_libraryMediaOnScreen = media;
        m_tagEditor->setMedia(media);
        m_viewer->updateDetails(detailsOf(media));
    }
}

int AppManager::currentLibraryMediaId() const
{
    return m_libraryMediaOnScreen.has_value() ? m_libraryMediaOnScreen->id : -1;
}

void AppManager::albumLoadSettled()
{
    if (!m_openingAlbum || m_albumMedia->isLoading())
    {
        return;
    }

    m_openingAlbum = false;
    if (m_albumMedia->count() == 0)
    {
        Q_EMIT albumNotOpened(m_albumMedia->errorMessage());
        return;
    }

    m_browsedLibrary = m_albumMedia.get();
    m_navigator->openLibraryMedia(m_albumMedia.get(), 0);
    Q_EMIT albumOpened();
}

void AppManager::uploadCurrentMedia()
{
    const QUrl source = m_viewer->mediaSource();
    if (source.isLocalFile())
    {
        m_uploader->addFiles({source});
    }
}

void AppManager::uploadCurrentFolder()
{
    const QUrl source = m_viewer->mediaSource();
    if (source.isLocalFile())
    {
        m_uploader->addFolder(QUrl::fromLocalFile(QFileInfo(source.toLocalFile()).path()), false);
    }
}

void AppManager::copyCurrentMedia()
{
    const QUrl source = m_viewer->mediaSource();
    if (source.isLocalFile())
    {
        m_mediaActions->copyLocalFile(source.toLocalFile());
    }
    else if (m_libraryMediaOnScreen.has_value())
    {
        m_mediaActions->copyLibraryMedia(*m_libraryMediaOnScreen);
    }
}

void AppManager::shareCurrentMedia(const QString& target)
{
    const QUrl source = m_viewer->mediaSource();
    if (source.isLocalFile())
    {
        m_mediaActions->shareLocalFile(source.toLocalFile(), target);
    }
    else if (m_libraryMediaOnScreen.has_value())
    {
        m_mediaActions->shareLibraryMedia(*m_libraryMediaOnScreen, target);
    }
}

void AppManager::openCurrentMediaFolder()
{
    const QUrl source = m_viewer->mediaSource();
    if (source.isLocalFile())
    {
        m_mediaActions->openContainingFolder(source.toLocalFile());
    }
    else if (m_libraryMediaOnScreen.has_value())
    {
        openFolderOf(*m_libraryMediaOnScreen);
    }
}

void AppManager::checkCurrentRotation()
{
    if (m_viewTransform->rotationAngle() == 0)
    {
        return;
    }

    const QUrl source = m_viewer->mediaSource();
    if (source.isLocalFile())
    {
        m_mediaActions->checkLocalRotation(source.toLocalFile());
    }
    else if (m_libraryMediaOnScreen.has_value())
    {
        m_mediaActions->checkLibraryRotation(*m_libraryMediaOnScreen);
    }
}

void AppManager::saveCurrentRotation()
{
    const int angle = m_viewTransform->rotationAngle();
    const QUrl source = m_viewer->mediaSource();
    if (angle == 0)
    {
        return;
    }

    if (source.isLocalFile())
    {
        m_mediaActions->saveLocalRotation(source.toLocalFile(), angle);
    }
    else if (m_libraryMediaOnScreen.has_value())
    {
        m_mediaActions->saveLibraryRotation(m_libraryMediaOnScreen->id, angle);
    }
}

void AppManager::copyLibraryMedia(library::Library* list, int row)
{
    if (const std::optional<server_client::Media> media = list->mediaAt(row))
    {
        m_mediaActions->copyLibraryMedia(*media);
    }
}

void AppManager::openLibraryMediaFolder(library::Library* list, int row)
{
    if (const std::optional<server_client::Media> media = list->mediaAt(row))
    {
        openFolderOf(*media);
    }
}

void AppManager::downloadCurrentMedia(const QUrl& folder)
{
    if (m_libraryMediaOnScreen.has_value() && m_libraryMediaOnScreen->mediaKind == server_client::MediaKind::Video)
    {
        m_downloader->download({*m_libraryMediaOnScreen}, folder);
    }
}

void AppManager::downloadLibraryMedia(library::Library* list, int row, const QUrl& folder)
{
    QList<server_client::Media> videos = list->chosenMedia(row);
    videos.removeIf(
        [](const server_client::Media& media) { return media.mediaKind != server_client::MediaKind::Video; });
    m_downloader->download(videos, folder);
}

void AppManager::deleteCurrentMedia()
{
    if (m_variants->count() > 0)
    {
        m_variants->deleteCurrent();
    }
    else if (m_navigator->isBrowsingLibrary() && m_libraryMediaOnScreen.has_value())
    {
        m_browsedLibrary->deleteItem(*m_libraryMediaOnScreen);
    }
}

void AppManager::placeVariants(const QList<int>& mediaIds, const QList<int>& askWith)
{
    m_library->placeVariants(mediaIds, askWith);
    m_albumMedia->placeVariants(mediaIds, askWith);
    reloadAlbums();
}

void AppManager::replaceInLists(const server_client::Media& media)
{
    m_library->replaceMedia(media);
    m_albumMedia->replaceMedia(media);
    m_variants->replaceMedia(media);
}

void AppManager::trashCurrentFile()
{
    const QUrl file = m_viewer->mediaSource();
    if (file.isLocalFile())
    {
        m_mediaActions->moveToTrash(file.toLocalFile());
    }
}

void AppManager::openFolderOf(const server_client::Media& media)
{
    if (!m_connection->localLibraryDir().isEmpty())
    {
        m_mediaActions->openContainingFolder(QDir(m_connection->localLibraryDir()).filePath(media.storagePath));
    }
}

void AppManager::showLibraryMedia(int row)
{
    showLibraryItem(m_browsedLibrary != nullptr ? m_browsedLibrary->mediaAt(row) : std::nullopt);
}

void AppManager::showLibraryItem(const std::optional<server_client::Media>& media)
{
    m_tagEditor->setMedia(media);
    m_variants->setMedia(media);
    m_libraryMediaOnScreen = media;
    const server_client::ServerClient* client = m_connection->loggedInClient();
    if (!media.has_value() || client == nullptr)
    {
        m_videoPlayer->close();
        return;
    }

    if (media->mediaKind == server_client::MediaKind::Video)
    {
        // The viewer shows the poster frame until the video plays over it.
        m_viewer->openServerMedia(client->thumbnailUrl(media->thumbnailLink, server_client::ThumbnailSize::Large),
                                  detailsOf(*media));
        m_videoPlayer->openLibraryVideo(media->id);
        return;
    }

    m_videoPlayer->close();
    m_viewer->openServerMedia(client->fileUrl(*media), detailsOf(*media));
}

}  // namespace photobook::app_manager
