/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "app_manager/AppManager.hpp"

#include <memory>

#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QStandardPaths>

#include "Albums.hpp"
#include "BulkTagEditor.hpp"
#include "ConnectionFactory.hpp"
#include "FolderScannerFactory.hpp"
#include "HiddenFilterEditor.hpp"
#include "ImageActionsFactory.hpp"
#include "ImageLoaderFactory.hpp"
#include "Library.hpp"
#include "LibraryView.hpp"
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
using photobook::viewer::Viewer;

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

Viewer::ImageDetails detailsOf(const photobook::server_client::Image& image)
{
    Viewer::ImageDetails details;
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
    , m_viewer(std::make_unique<viewer::Viewer>(image_loader::createImageLoader()))
    , m_viewTransform(std::make_unique<view_transform::ViewTransform>())
    , m_navigator(std::make_unique<navigator::Navigator>(
          folder_scanner::createFolderScanner(image_loader::createImageLoader())))
    , m_slideshow(std::make_unique<slideshow::Slideshow>(m_navigator.get(), m_settings.get()))
    , m_connection(connection::createConnection(m_settings.get()))
    , m_library(std::make_unique<library::Library>(m_connection.get()))
    , m_albums(std::make_unique<library::Albums>(m_connection.get(), m_settings.get()))
    , m_albumImages(std::make_unique<library::Library>(m_connection.get(), library::Library::Content::Album))
    , m_libraryView(std::make_unique<library_view::LibraryView>(m_settings.get()))
    , m_tagEditor(std::make_unique<tag_editor::TagEditor>(m_connection.get()))
    , m_tagPaneLayout(std::make_unique<tag_editor::TagPaneLayout>(m_settings.get()))
    , m_bulkTagEditor(std::make_unique<tag_editor::BulkTagEditor>(m_connection.get()))
    , m_uploadTagEditor(std::make_unique<tag_editor::UploadTagEditor>(m_connection.get()))
    , m_uploader(uploader::createUploader(m_connection.get(), m_uploadTagEditor.get()))
    , m_hiddenFilterEditor(std::make_unique<tag_editor::HiddenFilterEditor>(m_connection.get()))
    , m_searchSuggestions(std::make_unique<tag_editor::SearchSuggestions>(m_connection.get()))
    , m_imageActions(image_actions::createImageActions(m_connection.get()))
    , m_videoPlayer(video_player::createVideoPlayer(m_connection.get(), m_settings.get()))
    , m_serverCredentials(std::make_shared<network_access::ServerCredentials>())
    , m_networkAccessFactory(network_access::createNetworkAccessFactory(
          m_serverCredentials,
          QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/server")))
{
    connect(m_navigator.get(), &navigator::Navigator::imageRequested, m_viewer.get(), &viewer::Viewer::openImage);
    connect(m_navigator.get(), &navigator::Navigator::libraryImageRequested, this, &AppManager::showLibraryImage);

    // Only library images have tags to edit. Runs after the viewer has opened the file, so it knows a video.
    connect(m_navigator.get(), &navigator::Navigator::imageRequested, this, [this](const QString& filePath) {
        m_tagEditor->setImage(std::nullopt);
        m_libraryImageOnScreen.reset();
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
        m_bulkTagEditor->setImages(m_library->selectedImages());
    });
    connect(m_bulkTagEditor.get(),
            &tag_editor::BulkTagEditor::imageUpdated,
            m_library.get(),
            &library::Library::replaceImage);

    connect(m_uploader.get(), &uploader::Uploader::finished, m_library.get(), &library::Library::reload);
    // Uploads go on in the background, also while the Albums tab is shown; it reloads itself when shown.
    connect(m_uploader.get(), &uploader::Uploader::finished, m_albums.get(), &library::Albums::reload);

    // Saved hidden filters change what the server leaves out of a search, so the search runs again.
    connect(
        m_hiddenFilterEditor.get(), &tag_editor::HiddenFilterEditor::saved, m_library.get(), &library::Library::reload);

    connect(m_tagEditor.get(), &tag_editor::TagEditor::saved, this, [this](const server_client::Image& image) {
        m_library->replaceImage(image);
        m_albumImages->replaceImage(image);
        m_libraryImageOnScreen = image;  // a tag that forms the path may have moved its file
        m_viewer->updateDetails(detailsOf(image));
    });

    // Now in the file, so no longer turned by the view
    connect(m_imageActions.get(),
            &image_actions::ImageActions::rotationSaved,
            m_viewer.get(),
            &viewer::Viewer::reloadImage);
    // The new revision is a new address for the file and its thumbnail.
    connect(m_imageActions.get(),
            &image_actions::ImageActions::libraryRotationSaved,
            this,
            [this](const server_client::Image& image) {
                m_library->replaceImage(image);
                m_albumImages->replaceImage(image);
                if (m_libraryImageOnScreen.has_value() && m_libraryImageOnScreen->id == image.id &&
                    m_connection->client() != nullptr)
                {
                    m_libraryImageOnScreen = image;
                    m_viewer->openServerImage(m_connection->client()->fileUrl(image), detailsOf(image));
                }
            });

    connect(m_viewer.get(), &viewer::Viewer::currentImageChanged, m_viewTransform.get(), [this]() {
        m_viewTransform->showImage(m_viewer->imageDisplaySize());
    });

    connect(m_connection.get(), &connection::Connection::stateChanged, this, [this]() {
        m_serverCredentials->setLogin(QUrl(m_connection->serverAddress()), m_connection->token());
    });

    m_connection->restoreLogin();  // logged in last time: logged in again, without asking
}

AppManager::~AppManager() = default;

viewer::Viewer* AppManager::viewer() const
{
    return m_viewer.get();
}

view_transform::ViewTransform* AppManager::viewTransform() const
{
    return m_viewTransform.get();
}

navigator::Navigator* AppManager::navigator() const
{
    return m_navigator.get();
}

slideshow::Slideshow* AppManager::slideshow() const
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

library_view::LibraryView* AppManager::libraryView() const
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

QQmlNetworkAccessManagerFactory* AppManager::networkAccessFactory() const
{
    return m_networkAccessFactory.get();
}

void AppManager::openImage(const QUrl& fileUrl)
{
    m_navigator->openImage(fileUrl.toLocalFile());
}

void AppManager::openFolder(const QUrl& folderUrl)
{
    m_navigator->openFolder(folderUrl.toLocalFile());
}

void AppManager::openLibraryImage(int row)
{
    m_openingAlbum = false;
    m_browsedLibrary = m_library.get();
    m_navigator->openLibraryImage(m_library.get(), row);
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
    m_navigator->openLibraryImage(m_albumImages.get(), 0);
    Q_EMIT albumOpened();
}

void AppManager::uploadCurrentImage()
{
    const QUrl image = m_viewer->imageSource();
    if (image.isLocalFile())
    {
        m_uploader->addFiles({image});
    }
}

void AppManager::uploadCurrentFolder()
{
    const QUrl image = m_viewer->imageSource();
    if (image.isLocalFile())
    {
        m_uploader->addFolder(QUrl::fromLocalFile(QFileInfo(image.toLocalFile()).path()), false);
    }
}

void AppManager::copyCurrentImage()
{
    const QUrl image = m_viewer->imageSource();
    if (image.isLocalFile())
    {
        m_imageActions->copyLocalImage(image.toLocalFile());
    }
    else if (m_libraryImageOnScreen.has_value())
    {
        m_imageActions->copyLibraryImage(*m_libraryImageOnScreen);
    }
}

void AppManager::openCurrentImageFolder()
{
    const QUrl image = m_viewer->imageSource();
    if (image.isLocalFile())
    {
        m_imageActions->openContainingFolder(image.toLocalFile());
    }
    else if (m_libraryImageOnScreen.has_value())
    {
        openFolderOf(*m_libraryImageOnScreen);
    }
}

void AppManager::saveCurrentRotation()
{
    const int angle = m_viewTransform->rotationAngle();
    const QUrl image = m_viewer->imageSource();
    if (angle == 0)
    {
        return;
    }

    if (image.isLocalFile())
    {
        m_imageActions->saveLocalRotation(image.toLocalFile(), angle);
    }
    else if (m_libraryImageOnScreen.has_value())
    {
        m_imageActions->saveLibraryRotation(m_libraryImageOnScreen->id, angle);
    }
}

void AppManager::copyLibraryImage(int row)
{
    if (const std::optional<server_client::Image> image = m_library->imageAt(row))
    {
        m_imageActions->copyLibraryImage(*image);
    }
}

void AppManager::openLibraryImageFolder(int row)
{
    if (const std::optional<server_client::Image> image = m_library->imageAt(row))
    {
        openFolderOf(*image);
    }
}

void AppManager::openFolderOf(const server_client::Image& image)
{
    if (!m_connection->localLibraryDir().isEmpty())
    {
        m_imageActions->openContainingFolder(QDir(m_connection->localLibraryDir()).filePath(image.storagePath));
    }
}

void AppManager::showLibraryImage(int row)
{
    const std::optional<server_client::Image> image =
        m_browsedLibrary != nullptr ? m_browsedLibrary->imageAt(row) : std::nullopt;
    m_tagEditor->setImage(image);
    m_libraryImageOnScreen = image;
    if (!image.has_value() || m_connection->client() == nullptr)
    {
        m_videoPlayer->close();
        return;
    }

    if (image->mediaKind == server_client::MediaKind::Video)
    {
        // The viewer shows the poster frame until the video plays over it.
        m_viewer->openServerImage(
            m_connection->client()->thumbnailUrl(image->thumbnailLink, server_client::ThumbnailSize::Large),
            detailsOf(*image));
        m_videoPlayer->openLibraryVideo(image->id);
        return;
    }

    m_videoPlayer->close();
    m_viewer->openServerImage(m_connection->client()->fileUrl(*image), detailsOf(*image));
}

}  // namespace photobook::app_manager
