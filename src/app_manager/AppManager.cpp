/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "app_manager/AppManager.hpp"

#include <memory>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QStandardPaths>

#include "Albums.hpp"
#include "BulkTagEditor.hpp"
#include "ConnectionFactory.hpp"
#include "HiddenFilterEditor.hpp"
#include "ImageActionsFactory.hpp"
#include "Library.hpp"
#include "LibraryView.hpp"
#include "LocalMediaFactory.hpp"
#include "Navigator.hpp"
#include "SearchSuggestions.hpp"
#include "SettingsFactory.hpp"
#include "Slideshow.hpp"
#include "TagEditor.hpp"
#include "TagPaneLayout.hpp"
#include "UploadTagEditor.hpp"
#include "UploaderFactory.hpp"
#include "VideoPlayerFactory.hpp"
#include "ViewTransform.hpp"
#include "Viewer.hpp"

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

Viewer::MediaDetails detailsOf(const photobook::server_client::Media& image)
{
    Viewer::MediaDetails details;
    details.fileName = image.originalFilename;
    details.displaySize = QSize(image.width, image.height);
    details.mimeType = image.mimeType;
    details.fileSize = image.fileSize;
    details.takenAt = image.takenAt;
    details.takenAtSource = takenAtSourceFor(image.takenAtSource);
    details.importedAt = image.importedAt;
    details.location = image.storagePath;
    details.video = image.mediaKind == photobook::server_client::MediaKind::Video;
    return details;
}

}  // namespace

namespace photobook::app_manager
{

AppManager::AppManager(QObject* parent)
    : QObject(parent)
    , m_settings(settings::createSettings())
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
    , m_albumImages(std::make_unique<library::Library>(m_connection.get(), library::Library::Content::Album))
    , m_libraryView(std::make_unique<library::LibraryView>(m_settings.get()))
    , m_tagEditor(std::make_unique<tag_editor::TagEditor>(m_connection.get()))
    , m_tagPaneLayout(std::make_unique<tag_editor::TagPaneLayout>(m_settings.get()))
    , m_bulkTagEditor(std::make_unique<tag_editor::BulkTagEditor>(m_connection.get()))
    , m_uploadTagEditor(std::make_unique<tag_editor::UploadTagEditor>(m_connection.get()))
    , m_uploader(uploader::createUploader(m_connection.get(), m_uploadTagEditor.get(), m_webMediaFetcher.get()))
    , m_hiddenFilterEditor(std::make_unique<tag_editor::HiddenFilterEditor>(m_connection.get()))
    , m_searchSuggestions(std::make_unique<tag_editor::SearchSuggestions>(m_connection.get()))
    , m_imageActions(image_actions::createImageActions(m_connection.get()))
    , m_videoPlayer(video_player::createVideoPlayer(m_connection.get(), m_settings.get()))
    , m_downloader(std::make_unique<downloader::Downloader>(m_connection.get(), m_settings.get()))
    , m_updateCheck(std::make_unique<updates::UpdateCheck>(m_settings.get(), QCoreApplication::applicationVersion()))
    , m_serverUpdateNotice(std::make_unique<updates::ServerUpdateNotice>(m_settings.get()))
    , m_serverCredentials(std::make_shared<connection::ServerCredentials>())
    , m_networkAccessFactory(connection::createNetworkAccessFactory(
          m_serverCredentials,
          QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/server")))
{
    m_webMediaFetcher->emptyFolder();  // images dropped in an earlier run
    m_updateCheck->start();
    connect(m_connection.get(), &connection::Connection::serverChanged, this, [this]() {
        m_serverUpdateNotice->offer(m_connection->serverUpdateVersion(),
                                    m_connection->serverUpdateSameLine(),
                                    m_connection->serverUpdatePageUrl());
    });
    connect(m_navigator.get(), &viewer::Navigator::fileRequested, m_viewer.get(), &viewer::Viewer::openFile);
    connect(m_navigator.get(), &viewer::Navigator::webMediaLoading, this, [this](const QString& fileName) {
        m_tagEditor->setMedia(std::nullopt);
        m_libraryMediaOnScreen.reset();
        m_videoPlayer->close();
        m_viewer->showLoading(fileName);
    });
    connect(m_navigator.get(), &viewer::Navigator::webMediaFailed, m_viewer.get(), &viewer::Viewer::showFailure);
    connect(m_navigator.get(), &viewer::Navigator::nothingLeftToShow, this, &AppManager::nothingLeftToShow);
    connect(m_imageActions.get(),
            &image_actions::ImageActions::movedToTrash,
            m_navigator.get(),
            &viewer::Navigator::removeFile);

    // An album's order or content changed: its cover and count may have too; a removed item keeps its other tags.
    connect(m_albumImages.get(), &library::Library::changingAlbumChanged, this, [this]() {
        if (!m_albumImages->isChangingAlbum())
        {
            m_albums->reload();
        }
    });
    connect(m_albumImages.get(),
            &library::Library::removedFromAlbum,
            this,
            [this](const QList<server_client::Media>& media) {
                for (const server_client::Media& item : media)
                {
                    m_library->replaceMedia(item);
                }
            });

    // The items' tags changed: the open album follows its new name, the other lists load again.
    connect(
        m_albums.get(), &library::Albums::albumRenamed, this, [this](const QString& oldName, const QString& newName) {
            if (library::Albums::isSameAlbum(m_albumImages->albumName(), oldName))
            {
                m_albumImages->openAlbum(newName);
            }

            m_library->reload();
            reloadMediaOnScreen();
        });

    // What is deleted from one list goes from the other too, and from the albums' counts and covers.
    for (const auto& [from, to] :
         {std::pair{m_library.get(), m_albumImages.get()}, std::pair{m_albumImages.get(), m_library.get()}})
    {
        connect(from, &library::Library::mediaDeleted, this, [this, to](const QList<int>& mediaIds) {
            to->removeMedia(mediaIds);
            m_albums->reload();
        });
        connect(from, &library::Library::deleteFailed, this, &AppManager::deleteFailed);
    }

    connect(m_navigator.get(), &viewer::Navigator::libraryMediaRequested, this, &AppManager::showLibraryMedia);

    // Only library images have tags to edit. Runs after the viewer has opened the file, so it knows a video.
    connect(m_navigator.get(), &viewer::Navigator::fileRequested, this, [this](const QString& filePath) {
        m_tagEditor->setMedia(std::nullopt);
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
    connect(m_albumImages.get(),
            &library::Library::loadingChanged,
            this,
            &AppManager::albumLoadSettled,
            Qt::QueuedConnection);

    connect(m_library.get(), &library::Library::selectionChanged, this, [this]() {
        m_bulkTagEditor->setMedia(m_library->selectedImages());
    });
    connect(m_bulkTagEditor.get(),
            &tag_editor::BulkTagEditor::mediaUpdated,
            m_library.get(),
            &library::Library::replaceMedia);

    connect(m_uploader.get(), &uploader::Uploader::finished, m_library.get(), &library::Library::reload);
    // Uploads go on in the background, also while the Albums tab is shown; it reloads itself when shown.
    connect(m_uploader.get(), &uploader::Uploader::finished, m_albums.get(), &library::Albums::reload);

    // Saved hidden filters change what the server leaves out of a search, so the search runs again.
    connect(
        m_hiddenFilterEditor.get(), &tag_editor::HiddenFilterEditor::saved, m_library.get(), &library::Library::reload);

    connect(m_tagEditor.get(), &tag_editor::TagEditor::saved, this, [this](const server_client::Media& image) {
        m_library->replaceMedia(image);
        m_albumImages->replaceMedia(image);
        m_libraryMediaOnScreen = image;  // a tag that forms the path may have moved its file
        m_viewer->updateDetails(detailsOf(image));
    });

    // The rotation is saved into the file, so the view must stop turning it
    connect(m_imageActions.get(),
            &image_actions::ImageActions::rotationSaved,
            m_viewer.get(),
            &viewer::Viewer::reloadImage);
    // The new revision is a new address for the file and its thumbnail.
    connect(m_imageActions.get(),
            &image_actions::ImageActions::libraryRotationSaved,
            this,
            [this](const server_client::Media& image) {
                m_library->replaceMedia(image);
                m_albumImages->replaceMedia(image);
                if (m_libraryMediaOnScreen.has_value() && m_libraryMediaOnScreen->id == image.id &&
                    m_connection->client() != nullptr)
                {
                    m_libraryMediaOnScreen = image;
                    m_viewer->openServerMedia(m_connection->client()->fileUrl(image), detailsOf(image));
                }
            });

    // Photos shrink to fit; videos fit as the player says.
    connect(m_viewer.get(), &viewer::Viewer::currentMediaChanged, m_viewTransform.get(), [this]() {
        m_viewTransform->showImage(m_viewer->mediaDisplaySize(),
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
    return m_albumImages.get();
}

library::LibraryView* AppManager::libraryView() const
{
    return m_libraryView.get();
}

tag_editor::TagEditor* AppManager::tagEditor() const
{
    return m_tagEditor.get();
}

tag_editor::TagPaneLayout* AppManager::tagPaneLayout() const
{
    return m_tagPaneLayout.get();
}

tag_editor::BulkTagEditor* AppManager::bulkTagEditor() const
{
    return m_bulkTagEditor.get();
}

tag_editor::UploadTagEditor* AppManager::uploadTagEditor() const
{
    return m_uploadTagEditor.get();
}

tag_editor::HiddenFilterEditor* AppManager::hiddenFilterEditor() const
{
    return m_hiddenFilterEditor.get();
}

tag_editor::SearchSuggestions* AppManager::searchSuggestions() const
{
    return m_searchSuggestions.get();
}

image_actions::ImageActions* AppManager::imageActions() const
{
    return m_imageActions.get();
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
    m_albumImages->openAlbum(album->name);
}

void AppManager::openAlbumOverview(const QString& albumName)
{
    m_openingAlbum = false;
    m_albumImages->openAlbum(albumName);
}

void AppManager::openAlbumMedia(int row)
{
    m_openingAlbum = false;
    m_browsedLibrary = m_albumImages.get();
    m_navigator->openLibraryMedia(m_albumImages.get(), row);
}

void AppManager::reloadMediaOnScreen()
{
    if (!m_libraryMediaOnScreen.has_value() || m_connection->client() == nullptr)
    {
        return;
    }

    const int mediaId = m_libraryMediaOnScreen->id;
    m_connection->client()->media(mediaId).then(
        this, [this, mediaId](const server_client::Result<server_client::Media>& media) {
            if (media.has_value() && m_libraryMediaOnScreen.has_value() && m_libraryMediaOnScreen->id == mediaId)
            {
                m_libraryMediaOnScreen = *media;
                m_tagEditor->setMedia(*media);
                m_viewer->updateDetails(detailsOf(*media));
            }
        });
}

int AppManager::currentLibraryMediaId() const
{
    return m_libraryMediaOnScreen.has_value() ? m_libraryMediaOnScreen->id : -1;
}

void AppManager::albumLoadSettled()
{
    if (!m_openingAlbum || m_albumImages->isLoading())
    {
        return;
    }

    m_openingAlbum = false;
    if (m_albumImages->count() == 0)
    {
        Q_EMIT albumNotOpened(m_albumImages->errorMessage());
        return;
    }

    m_browsedLibrary = m_albumImages.get();
    m_navigator->openLibraryMedia(m_albumImages.get(), 0);
    Q_EMIT albumOpened();
}

void AppManager::uploadCurrentMedia()
{
    const QUrl image = m_viewer->mediaSource();
    if (image.isLocalFile())
    {
        m_uploader->addFiles({image});
    }
}

void AppManager::uploadCurrentFolder()
{
    const QUrl image = m_viewer->mediaSource();
    if (image.isLocalFile())
    {
        m_uploader->addFolder(QUrl::fromLocalFile(QFileInfo(image.toLocalFile()).path()), false);
    }
}

void AppManager::copyCurrentMedia()
{
    const QUrl image = m_viewer->mediaSource();
    if (image.isLocalFile())
    {
        m_imageActions->copyLocalFile(image.toLocalFile());
    }
    else if (m_libraryMediaOnScreen.has_value())
    {
        m_imageActions->copyLibraryMedia(*m_libraryMediaOnScreen);
    }
}

void AppManager::openCurrentMediaFolder()
{
    const QUrl image = m_viewer->mediaSource();
    if (image.isLocalFile())
    {
        m_imageActions->openContainingFolder(image.toLocalFile());
    }
    else if (m_libraryMediaOnScreen.has_value())
    {
        openFolderOf(*m_libraryMediaOnScreen);
    }
}

void AppManager::saveCurrentRotation()
{
    const int angle = m_viewTransform->rotationAngle();
    const QUrl image = m_viewer->mediaSource();
    if (angle == 0)
    {
        return;
    }

    if (image.isLocalFile())
    {
        m_imageActions->saveLocalRotation(image.toLocalFile(), angle);
    }
    else if (m_libraryMediaOnScreen.has_value())
    {
        m_imageActions->saveLibraryRotation(m_libraryMediaOnScreen->id, angle);
    }
}

void AppManager::copyLibraryMedia(library::Library* list, int row)
{
    if (const std::optional<server_client::Media> media = list->mediaAt(row))
    {
        m_imageActions->copyLibraryMedia(*media);
    }
}

void AppManager::openLibraryMediaFolder(library::Library* list, int row)
{
    if (const std::optional<server_client::Media> image = list->mediaAt(row))
    {
        openFolderOf(*image);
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
    if (m_navigator->isBrowsingLibrary() && m_browsedLibrary != nullptr)
    {
        m_browsedLibrary->deleteMediaAt(m_navigator->currentIndex());
    }
}

void AppManager::trashCurrentFile()
{
    const QUrl file = m_viewer->mediaSource();
    if (file.isLocalFile())
    {
        m_imageActions->moveToTrash(file.toLocalFile());
    }
}

void AppManager::openFolderOf(const server_client::Media& image)
{
    if (!m_connection->localLibraryDir().isEmpty())
    {
        m_imageActions->openContainingFolder(QDir(m_connection->localLibraryDir()).filePath(image.storagePath));
    }
}

void AppManager::showLibraryMedia(int row)
{
    const std::optional<server_client::Media> image =
        m_browsedLibrary != nullptr ? m_browsedLibrary->mediaAt(row) : std::nullopt;
    m_tagEditor->setMedia(image);
    m_libraryMediaOnScreen = image;
    if (!image.has_value() || m_connection->client() == nullptr)
    {
        m_videoPlayer->close();
        return;
    }

    if (image->mediaKind == server_client::MediaKind::Video)
    {
        // The viewer shows the poster frame until the video plays over it.
        m_viewer->openServerMedia(
            m_connection->client()->thumbnailUrl(image->thumbnailLink, server_client::ThumbnailSize::Large),
            detailsOf(*image));
        m_videoPlayer->openLibraryVideo(image->id);
        return;
    }

    m_videoPlayer->close();
    m_viewer->openServerMedia(m_connection->client()->fileUrl(*image), detailsOf(*image));
}

}  // namespace photobook::app_manager
