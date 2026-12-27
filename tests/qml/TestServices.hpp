/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <algorithm>
#include <memory>
#include <numeric>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QObject>
#include <QTemporaryDir>
#include <QUrl>
#include <QUrlQuery>

#include "AlbumEditor.hpp"
#include "Albums.hpp"
#include "BulkAlbumEditor.hpp"
#include "Connection.hpp"
#include "Downloader.hpp"
#include "Library.hpp"
#include "LibraryView.hpp"
#include "LocalMediaFactory.hpp"
#include "MediaActions.hpp"
#include "MediaLoader.hpp"
#include "Namespaces.hpp"
#include "Navigator.hpp"
#include "NewAlbumForm.hpp"
#include "SearchSuggestions.hpp"
#include "ServerClient.hpp"
#include "ServerUpdateNotice.hpp"
#include "Settings.hpp"
#include "SidebarWidth.hpp"
#include "Slideshow.hpp"
#include "TabQueryCheck.hpp"
#include "TagEditor.hpp"
#include "TagPaneLayout.hpp"
#include "UpdateCheck.hpp"
#include "UploadTagEditor.hpp"
#include "Uploader.hpp"
#include "Variants.hpp"
#include "VideoPlayer.hpp"
#include "VideoPreview.hpp"
#include "ViewTransform.hpp"
#include "Viewer.hpp"
#include "fakes/FakeFileManager.hpp"
#include "fakes/FakeFrameGrabber.hpp"
#include "fakes/FakeMediaLoader.hpp"
#include "fakes/FakeServer.hpp"
#include "fakes/FakeTokenStore.hpp"
#include "fakes/FakeTrash.hpp"
#include "fakes/KeptLogin.hpp"
#include "fakes/MediaJson.hpp"

namespace photobook::tests
{

// Real services for QML parts that need them, over fakes: a viewer showing a photo from a fake image loader,
// and a tag editor and an uploader of a connection that is not logged in, with a folder of images to upload.
// An account connection of its own, logged in to a fake server: the search suggestions, the tab query check, the albums
// (vacation_2015 and garden) and the library view use it, and a
// tag editor for the tag pane, which shows a library photo once asked to. Registered for the QML tests in TestQml.cpp.
class TestServices : public QObject
{
    Q_OBJECT

    Q_PROPERTY(photobook::viewer::Viewer* viewer READ viewer CONSTANT)
    // With the viewer, for a whole viewer page: its connection is not logged in.
    Q_PROPERTY(photobook::viewer::ViewTransform* viewTransform READ viewTransform CONSTANT)
    Q_PROPERTY(photobook::viewer::Navigator* navigator READ navigator CONSTANT)
    Q_PROPERTY(photobook::connection::Connection* connection READ connection CONSTANT)
    Q_PROPERTY(photobook::media_actions::MediaActions* mediaActions READ mediaActions CONSTANT)
    // Logged in as a user an admin let delete: showLibraryPhoto() for the viewer, showLocalPhoto() back
    Q_PROPERTY(photobook::connection::Connection* deleterConnection READ deleterConnection CONSTANT)
    // An album "trip" of media 11 to 16 for the deleter, once openSampleAlbum() has loaded it; moves and removals are
    // answered as done
    Q_PROPERTY(photobook::library::Library* albumMedia READ albumMedia CONSTANT)
    // The same album, "Our Trip": a comic, sunny, of 2015, rated public by its media. The server applies the name, tag
    // and rating it is sent; the tag "garden" is taken.
    Q_PROPERTY(photobook::tag_editor::AlbumEditor* albumEditor READ albumEditor CONSTANT)
    // Of the deleter's server: 21, 22 and 23, a video of 1:02, once showVariants() has loaded them. The server puts 22
    // first and unlinks each of them; a chosen one becomes the current one.
    Q_PROPERTY(photobook::library::Variants* variants READ variants CONSTANT)
    Q_PROPERTY(photobook::video_player::VideoPlayer* videoPlayer READ videoPlayer CONSTANT)
    Q_PROPERTY(photobook::viewer::Slideshow* slideshow READ slideshow CONSTANT)
    // Logged in, with a video whose storyboard has 100 frames 2224 ms apart, 160×90, ten to a row: openSampleVideo()
    Q_PROPERTY(photobook::video_player::VideoPlayer* previewPlayer READ previewPlayer CONSTANT)
    Q_PROPERTY(photobook::tag_editor::TagEditor* tagEditor READ tagEditor CONSTANT)
    Q_PROPERTY(photobook::tag_editor::UploadTagEditor* uploadTagEditor READ uploadTagEditor CONSTANT)
    // One logged in, so its fields get suggestions
    Q_PROPERTY(photobook::tag_editor::UploadTagEditor* accountUploadTagEditor READ accountUploadTagEditor CONSTANT)
    Q_PROPERTY(photobook::uploader::Uploader* uploader READ uploader CONSTANT)
    Q_PROPERTY(photobook::connection::Connection* accountConnection READ accountConnection CONSTANT)
    // Logged in to a server on this computer (its library in /srv/photobook-library); tests wait until it is
    Q_PROPERTY(photobook::connection::Connection* localConnection READ localConnection CONSTANT)
    Q_PROPERTY(photobook::tag_editor::SearchSuggestions* searchSuggestions READ searchSuggestions CONSTANT)
    Q_PROPERTY(photobook::library::TabQueryCheck* tabQueryCheck READ tabQueryCheck CONSTANT)
    Q_PROPERTY(photobook::tag_editor::SearchSuggestions* tabQuerySuggestions READ tabQuerySuggestions CONSTANT)
    Q_PROPERTY(photobook::library::Albums* albums READ albums CONSTANT)
    // For the albums selected there; the server applies the tags it is sent, until they are loaded again
    Q_PROPERTY(photobook::tag_editor::BulkAlbumEditor* bulkAlbumEditor READ bulkAlbumEditor CONSTANT)
    // Of the logged-in account, its folder remembered in the account's settings
    Q_PROPERTY(photobook::downloader::Downloader* downloader READ downloader CONSTANT)
    Q_PROPERTY(photobook::library::LibraryView* libraryView READ libraryView CONSTANT)
    Q_PROPERTY(photobook::tag_editor::TagEditor* paneTagEditor READ paneTagEditor CONSTANT)
    Q_PROPERTY(photobook::tag_editor::TagPaneLayout* tagPaneLayout READ tagPaneLayout CONSTANT)
    Q_PROPERTY(photobook::settings::SidebarWidth* librarySidebarWidth READ librarySidebarWidth CONSTANT)
    Q_PROPERTY(photobook::settings::SidebarWidth* tagPaneWidth READ tagPaneWidth CONSTANT)
    Q_PROPERTY(photobook::settings::SidebarWidth* settingsSidebarWidth READ settingsSidebarWidth CONSTANT)
    Q_PROPERTY(photobook::tag_editor::NewAlbumForm* newAlbumForm READ newAlbumForm CONSTANT)  // of the account server
    Q_PROPERTY(photobook::tag_editor::SearchSuggestions* albumSearchSuggestions READ albumSearchSuggestions CONSTANT)
    Q_PROPERTY(QUrl sampleFolder READ sampleFolder CONSTANT)  // holiday/beach.jpg, holiday/day2/sunset.jpg
    // The app's own update check, for an app of version 0.3.0; it never asks the network (see announceRelease)
    Q_PROPERTY(photobook::updates::UpdateCheck* updateCheck READ updateCheck CONSTANT)
    // The server's update notice, fed by announceServerRelease
    Q_PROPERTY(photobook::updates::ServerUpdateNotice* serverUpdateNotice READ serverUpdateNotice CONSTANT)

public:
    TestServices()
        : m_settings(std::make_unique<settings::Settings>(m_folder.filePath(QStringLiteral("photobookrc"))))
        , m_connection(std::make_unique<connection::Connection>(
              [server = std::make_shared<fakes::FakeServer>()](const QUrl& url) {
                  return std::make_unique<server_client::ServerClient>(url, server);
              },
              std::make_unique<fakes::FakeTokenStore>(std::make_shared<fakes::Keyring>()),
              m_settings.get()))
        , m_viewer(std::make_unique<viewer::Viewer>(sampleMediaLoader()))
        , m_namespaces(std::make_unique<tag_editor::Namespaces>(m_connection.get()))
        , m_tagEditor(std::make_unique<tag_editor::TagEditor>(m_connection.get(), m_namespaces.get()))
        , m_uploadTagEditor(std::make_unique<tag_editor::UploadTagEditor>(m_connection.get(), m_namespaces.get()))
        , m_uploader(std::make_unique<uploader::Uploader>(
              m_connection.get(), m_uploadTagEditor.get(), std::make_unique<fakes::FakeTrash>(m_trashCan)))
        , m_videoPlayer(std::make_unique<video_player::VideoPlayer>(
              m_connection.get(),
              m_settings.get(),
              std::make_unique<video_player::VideoPreview>(std::make_unique<fakes::FakeFrameGrabber>())))
        , m_navigator(std::make_unique<viewer::Navigator>(local_media::createFolderScanner(sampleMediaLoader())))
        , m_slideshow(std::make_unique<viewer::Slideshow>(m_navigator.get(), m_settings.get()))
        , m_mediaActions(std::make_unique<media_actions::MediaActions>(
              m_connection.get(),
              std::make_unique<fakes::FakeFileManager>(std::make_shared<fakes::FileManagerWindows>()),
              std::make_unique<fakes::FakeTrash>(m_trashCan)))
    {
        m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));
        logInToTheAccountServer();
        logInOnThisComputer();
        m_deleterSettings = std::make_unique<settings::Settings>(m_folder.filePath(QStringLiteral("deleterrc")));
        m_deleterSettings->setServerUrl(QUrl(QStringLiteral("https://photos.example.org")));
        const QString api = QStringLiteral("https://photos.example.org/api/v1");
        // The album "crowd" has one more than the server changes at once
        m_deleterServer->answerWith(
            "GET", api + QStringLiteral("/media"), [](const server_client::HttpRequest& request) {
                QList<int> mediaIds{11, 12, 13, 14, 15, 16};
                if (fakes::queryValue(request, QStringLiteral("album")) == QLatin1String("crowd"))
                {
                    mediaIds.resize(1001);
                    std::iota(mediaIds.begin(), mediaIds.end(), 1);
                }

                return fakes::mediaPageJson(mediaIds, {}, static_cast<int>(mediaIds.size()));
            });
        m_deleterServer->answer("POST", api + QStringLiteral("/albums/trip/order"), fakes::response(204, {}));
        m_deleterServer->answer("POST",
                                api + QStringLiteral("/media/bulk-tags"),
                                fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray{}}}));
        answerWithTheTrip(api);
        m_deleterConnection = fakes::keptLoginConnection(
            m_deleterServer, m_deleterSettings.get(), QStringLiteral("https://photos.example.org"), {}, true);
        m_deleterConnection->restoreLogin();  // tests wait until it is logged in
        m_albumMedia = std::make_unique<library::Library>(m_deleterConnection.get(), library::Library::Content::Album);
        answerWithVariants(api);
        m_variants = std::make_unique<library::Variants>(m_deleterConnection.get());
        connect(m_variants.get(), &library::Variants::chosen, this, [this](const server_client::Media& media) {
            m_variants->setMedia(media);
        });
        m_deleterNamespaces = std::make_unique<tag_editor::Namespaces>(m_deleterConnection.get());
        m_albumNamespaces =
            std::make_unique<tag_editor::Namespaces>(m_deleterConnection.get(), tag_editor::Namespaces::Kind::Albums);
        m_albumEditor = std::make_unique<tag_editor::AlbumEditor>(
            m_deleterConnection.get(), m_albumNamespaces.get(), m_deleterNamespaces.get());
        for (const QString& image : {QStringLiteral("holiday/beach.jpg"), QStringLiteral("holiday/day2/sunset.jpg")})
        {
            const QString path = m_folder.filePath(image);
            QDir().mkpath(QFileInfo(path).path());
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly))
            {
                qFatal("Could not create test file %s", qPrintable(path));
            }
        }
    }

    viewer::Viewer* viewer() const
    {
        return m_viewer.get();
    }

    video_player::VideoPlayer* previewPlayer() const
    {
        return m_previewPlayer.get();
    }

    Q_INVOKABLE void openSampleVideo()
    {
        m_previewPlayer->openLibraryVideo(9);
    }

    viewer::Slideshow* slideshow() const
    {
        return m_slideshow.get();
    }

    video_player::VideoPlayer* videoPlayer() const

    {

        return m_videoPlayer.get();
    }

    tag_editor::TagEditor* tagEditor() const
    {
        return m_tagEditor.get();
    }

    tag_editor::Namespaces* namespaces() const
    {
        return m_namespaces.get();
    }

    tag_editor::UploadTagEditor* uploadTagEditor() const
    {
        return m_uploadTagEditor.get();
    }

    tag_editor::UploadTagEditor* accountUploadTagEditor() const
    {
        return m_accountUploadTagEditor.get();
    }

    uploader::Uploader* uploader() const
    {
        return m_uploader.get();
    }

    viewer::ViewTransform* viewTransform() const
    {
        return m_viewTransform.get();
    }

    viewer::Navigator* navigator() const
    {
        return m_navigator.get();
    }

    connection::Connection* connection() const
    {
        return m_connection.get();
    }

    media_actions::MediaActions* mediaActions() const
    {
        return m_mediaActions.get();
    }

    // As the app does once the shown image is turned
    Q_INVOKABLE void checkRotation(const QString& fileName)
    {
        m_mediaActions->forgetRotationCheck();
        m_mediaActions->checkLocalRotation(QStringLiteral("/photos/") + fileName);
    }

    connection::Connection* deleterConnection() const
    {
        return m_deleterConnection.get();
    }

    Q_INVOKABLE void showLibraryPhoto(const QString& cameraModel = {}, const QString& software = {})
    {
        viewer::Viewer::MediaDetails details;
        details.fileName = QStringLiteral("beach.jpg");
        details.displaySize = QSize(40, 30);
        details.mimeType = QStringLiteral("image/jpeg");
        details.cameraModel = cameraModel;
        details.software = software;
        m_viewer->openServerMedia(QUrl(QStringLiteral("https://photos.example.org/api/v1/media/5/file")), details);
    }

    // Without a player: only what the page offers for it
    Q_INVOKABLE void showLibraryVideo()
    {
        viewer::Viewer::MediaDetails details;
        details.fileName = QStringLiteral("walk.mp4");
        details.mimeType = QStringLiteral("video/mp4");
        details.video = true;
        m_viewer->openServerMedia(QUrl(QStringLiteral("https://photos.example.org/api/v1/media/6/file")), details);
    }

    // As the view shows a photo of this size, following the window
    Q_INVOKABLE void showSize(int width, int height)
    {
        m_viewTransform->showMedia(QSize(width, height));
    }

    // Shows the position in a folder of so many photos: the first
    Q_INVOKABLE void browsePhotos(int count)
    {
        const QDir folder(m_folder.filePath(QStringLiteral("photos%1").arg(count)));
        folder.mkpath(QStringLiteral("."));
        QImage image(QSize(4, 3), QImage::Format_RGB32);
        image.fill(Qt::darkCyan);
        for (int number = 1; number <= count; ++number)
        {
            image.save(folder.filePath(QStringLiteral("%1.jpg").arg(number)));
        }

        m_navigator->openFolder(folder.path());
    }

    Q_INVOKABLE void stopBrowsing()
    {
        m_navigator->clear();
    }

    library::Library* albumMedia() const
    {
        return m_albumMedia.get();
    }

    Q_INVOKABLE void openSampleAlbum(const QString& tag = QStringLiteral("trip"))
    {
        m_albumMedia->stopSelecting();
        m_albumMedia->openAlbum(tag);
        m_albumEditor->openAlbum(tag);
    }

    tag_editor::AlbumEditor* albumEditor() const
    {
        return m_albumEditor.get();
    }

    // The changes of the album the server was asked for, as their bodies
    Q_INVOKABLE QVariantList albumChanges() const
    {
        QVariantList changes;
        const QString url = QStringLiteral("https://photos.example.org/api/v1/albums/trip");
        for (const server_client::HttpRequest& request : m_deleterServer->requestsTo("PATCH", url))
        {
            changes.append(QJsonDocument::fromJson(request.body).object().toVariantMap());
        }

        return changes;
    }

    // The album moves the server was asked for, as their bodies
    Q_INVOKABLE QVariantList albumMoves() const
    {
        QVariantList moves;
        const QString moveUrl = QStringLiteral("https://photos.example.org/api/v1/albums/trip/order");
        for (const server_client::HttpRequest& request : m_deleterServer->requestsTo("POST", moveUrl))
        {
            moves.append(QJsonDocument::fromJson(request.body).object().toVariantMap());
        }

        return moves;
    }

    library::Variants* variants() const
    {
        return m_variants.get();
    }

    // As when the viewer shows the first of them
    Q_INVOKABLE void showVariants()
    {
        server_client::Media media;
        media.id = 21;
        media.variantCount = 3;
        m_variants->setMedia(std::nullopt);
        m_variants->setMedia(media);
    }

    Q_INVOKABLE void showNoVariants()
    {
        m_variants->setMedia(std::nullopt);
    }

    Q_INVOKABLE void showLocalPhoto()
    {
        m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));
    }

    // A dropped web image on its way, then one that failed
    Q_INVOKABLE void showDroppedImageLoading()
    {
        m_viewer->showLoading(QStringLiteral("lake.png"));
    }

    Q_INVOKABLE void showDroppedImageFailed()
    {
        m_viewer->showFailure(QStringLiteral("lake.png"),
                              QStringLiteral("The dropped address is not a photo or video."));
    }

    connection::Connection* accountConnection() const
    {
        return m_accountConnection.get();
    }

    connection::Connection* localConnection() const
    {
        return m_localConnection.get();
    }

    tag_editor::SearchSuggestions* searchSuggestions() const
    {
        return m_searchSuggestions.get();
    }

    library::TabQueryCheck* tabQueryCheck() const
    {
        return m_tabQueryCheck.get();
    }

    tag_editor::SearchSuggestions* tabQuerySuggestions() const
    {
        return m_tabQuerySuggestions.get();
    }

    downloader::Downloader* downloader() const
    {
        return m_downloader.get();
    }

    updates::UpdateCheck* updateCheck() const
    {
        return m_updateCheck.get();
    }

    updates::ServerUpdateNotice* serverUpdateNotice() const
    {
        return m_serverUpdateNotice.get();
    }

    // As if the server's info named this release (empty: none), and no notice was shown for a day
    Q_INVOKABLE void announceServerRelease(const QString& version, bool sameLine)
    {
        m_updateSettings->setLastServerUpdateNotice(QDateTime::currentDateTimeUtc().addDays(-2));
        m_serverUpdateNotice->offer(
            version, sameLine, QUrl(QStringLiteral("https://photos.example.org/admin/settings?section=updates")));
    }

    // As if this release was found today by an earlier check, and no notice shown for a day: the update check starts
    // again and offers it without a request.
    Q_INVOKABLE void announceRelease(const QString& version)
    {
        const QDateTime now = QDateTime::currentDateTimeUtc();
        m_updateSettings->setLastUpdateCheck(now);
        m_updateSettings->setLatestAppRelease(
            version, QUrl(QStringLiteral("https://github.com/example/photobook/releases/tag/v") + version));
        m_updateSettings->setLastAppUpdateNotice(now.addDays(-2));
        m_updateCheck->start();
    }

    // The account server's answers wait until released, e.g. while the selection moves on
    Q_INVOKABLE void holdAccountAnswers()
    {
        m_accountServer->holdAnswers = true;
    }

    Q_INVOKABLE void releaseAccountAnswers()
    {
        m_accountServer->holdAnswers = false;
        m_accountServer->releaseAnswers();
    }

    library::Albums* albums() const
    {
        return m_albums.get();
    }

    tag_editor::BulkAlbumEditor* bulkAlbumEditor() const
    {
        return m_bulkAlbumEditor.get();
    }

    library::LibraryView* libraryView() const
    {
        return m_libraryView.get();
    }

    // A media tab at the end, as the settings add one
    Q_INVOKABLE void addLibraryTab(const QString& name)
    {
        m_libraryView->tabs()->add({name, library::LibraryTabs::Kind::Media, {}});
    }

    // Library and Albums again, Library current: the tabs are in the settings the tests share
    Q_INVOKABLE void resetLibraryTabs()
    {
        library::LibraryTabs& tabs = *m_libraryView->tabs();
        for (int row = tabs.count() - 1; row >= 0; --row)
        {
            tabs.remove(row);  // all it may: the Albums tab and the last media tab stay
        }

        if (tabs.at(0).kind == library::LibraryTabs::Kind::Albums)
        {
            tabs.startMove(0);
            tabs.previewMove(1);
            tabs.finishMove();
        }

        tabs.update(0, {QStringLiteral("Library"), library::LibraryTabs::Kind::Media, {}});
        tabs.update(1, {QStringLiteral("Albums"), library::LibraryTabs::Kind::Albums, {}});
        tabs.setCurrent(0);
    }

    tag_editor::TagEditor* paneTagEditor() const
    {
        return m_paneTagEditor.get();
    }

    tag_editor::TagPaneLayout* tagPaneLayout() const
    {
        return m_tagPaneLayout.get();
    }

    settings::SidebarWidth* librarySidebarWidth() const
    {
        return m_librarySidebarWidth.get();
    }

    settings::SidebarWidth* tagPaneWidth() const
    {
        return m_tagPaneWidth.get();
    }

    settings::SidebarWidth* settingsSidebarWidth() const
    {
        return m_settingsSidebarWidth.get();
    }

    tag_editor::NewAlbumForm* newAlbumForm() const
    {
        return m_newAlbumForm.get();
    }

    tag_editor::SearchSuggestions* albumSearchSuggestions() const
    {
        return m_albumSearchSuggestions.get();
    }

    // What the account server was sent to make albums, oldest first: {"tag", "name", "tags"}
    Q_INVOKABLE QVariantList createdAlbums() const
    {
        QVariantList created;
        for (const server_client::HttpRequest& request :
             m_accountServer->requestsTo("POST", QStringLiteral("https://photos.example.org/api/v1/albums")))
        {
            created.append(QJsonDocument::fromJson(request.body).object().toVariantMap());
        }

        return created;
    }

    // A library photo on screen in the pane's tag editor, not being edited; its tags' counts come from the server.
    Q_INVOKABLE void showSamplePhoto()
    {
        showPhotoWith(samplePhotoTags(), 5);
    }

    // Another photo, with these tags; the server gives no counts for it.
    Q_INVOKABLE void showPhotoWith(const QStringList& tags, int id = 6)
    {
        server_client::Media photo;
        photo.id = id;
        photo.originalFilename = QStringLiteral("beach.jpg");
        photo.tags = tags;
        m_paneTagEditor->setMedia(photo);
    }

    // Another photo, some of whose tags the server added
    Q_INVOKABLE void showPhotoWithAutomaticTags(const QStringList& tags, const QStringList& autoTags)
    {
        server_client::Media photo;
        photo.id = 7;
        photo.originalFilename = QStringLiteral("beach.jpg");
        photo.tags = tags;
        photo.autoTags = autoTags;
        m_paneTagEditor->setMedia(photo);
    }

    static QJsonObject tripJson()
    {
        QJsonObject trip = fakes::albumJson(QStringLiteral("trip"), 6, 11, QStringLiteral("2026-11-22T10:00:00Z"));
        trip[QStringLiteral("name")] = QStringLiteral("Our Trip");
        trip[QStringLiteral("tags")] =
            QJsonArray{QStringLiteral("category:comic"), QStringLiteral("general:sunny"), QStringLiteral("meta:2015")};
        return trip;
    }

    void answerWithVariants(const QString& api)
    {
        const auto items = [](const QJsonArray& media) {
            return fakes::jsonResponse(200, {{QStringLiteral("items"), media}});
        };
        const QJsonObject video = fakes::videoJson(23, 62000);
        for (const int mediaId : {21, 22, 23})
        {
            const QString url = api + QStringLiteral("/media/%1/variants").arg(mediaId);
            m_deleterServer->answer("GET", url, items({fakes::imageJson(21), fakes::imageJson(22), video}));
            m_deleterServer->answer("POST", url + QStringLiteral("/unlink"), fakes::response(204, {}));
        }

        m_deleterServer->answer("POST",
                                api + QStringLiteral("/media/22/variants/first"),
                                items({fakes::imageJson(22), fakes::imageJson(21), video}));
    }

    void answerWithTheTrip(const QString& api)
    {
        const QJsonArray ratings{QStringLiteral("public"), QStringLiteral("private")};
        const QJsonArray categories{QStringLiteral("comic"), QStringLiteral("portfolio")};
        m_deleterServer->answer(
            "GET",
            api + QStringLiteral("/namespaces"),
            fakes::jsonResponse(200,
                                {{QStringLiteral("items"),
                                  QJsonArray{fakes::namespaceJson(QStringLiteral("rating"), true, ratings)}}}));
        m_deleterServer->answer(
            "GET",
            api + QStringLiteral("/album-namespaces"),
            fakes::jsonResponse(200,
                                {{QStringLiteral("items"),
                                  QJsonArray{fakes::namespaceJson(QStringLiteral("category"), true, categories),
                                             fakes::namespaceJson(QStringLiteral("general"), false),
                                             fakes::namespaceJson(QStringLiteral("meta"), false)}}}));
        m_deleterServer->answer("GET", api + QStringLiteral("/albums/trip"), fakes::jsonResponse(200, tripJson()));
        m_deleterServer->answerWith(
            "PATCH", api + QStringLiteral("/albums/trip"), [](const server_client::HttpRequest& request) {
                const QJsonObject changes = QJsonDocument::fromJson(request.body).object();
                if (changes.value(QStringLiteral("tag")) == QStringLiteral("garden"))
                {
                    return fakes::problem(409, "album_exists");
                }

                QJsonObject trip = tripJson();
                for (const QString& detail : {QStringLiteral("tag"), QStringLiteral("name"), QStringLiteral("rating")})
                {
                    if (changes.contains(detail))
                    {
                        trip[detail] = changes.value(detail);
                    }
                }

                trip[QStringLiteral("rating_is_chosen")] = changes.contains(QStringLiteral("rating"));
                return fakes::jsonResponse(200, trip);
            });
    }

    static QStringList samplePhotoTags()
    {
        return {QStringLiteral("album:vacation_2015"),
                QStringLiteral("author:sample_artist"),
                QStringLiteral("category:photo"),
                QStringLiteral("general:beach_day"),
                QStringLiteral("general:summer"),
                QStringLiteral("meta:jpeg")};
    }

    QUrl sampleFolder() const
    {
        return QUrl::fromLocalFile(m_folder.filePath(QStringLiteral("holiday")));
    }

    Q_INVOKABLE QUrl sampleFile(const QString& relativePath) const
    {
        return QUrl::fromLocalFile(m_folder.filePath(QStringLiteral("holiday/") + relativePath));
    }

private:
    // Answers every file with the same landscape photo, and an .mp4 file as a local video, without touching the disk.
    static std::unique_ptr<fakes::FakeMediaLoader> sampleMediaLoader()
    {
        auto mediaLoader = std::make_unique<fakes::FakeMediaLoader>();
        mediaLoader->resultFor = [](const QString& filePath) {
            local_media::MediaInfo mediaInfo;
            mediaInfo.filePath = filePath;
            if (filePath.endsWith(QLatin1String(".mp4")))
            {
                mediaInfo.mimeType = QStringLiteral("video/mp4");
                mediaInfo.video = true;
                return mediaInfo;
            }

            mediaInfo.displaySize = QSize(4000, 3000);
            mediaInfo.mimeType = QStringLiteral("image/jpeg");
            return mediaInfo;
        };
        return mediaLoader;
    }

    // The machine ID makes the connection ask; the server says it runs here. Its own check found a release of a new
    // line.
    void logInOnThisComputer()
    {
        const QString serverUrl = QStringLiteral("https://photos.example.org");
        m_localServer->answer(
            "GET",
            serverUrl + QStringLiteral("/api/v1/server/info"),
            fakes::jsonResponse(200,
                                {{QStringLiteral("name"), QStringLiteral("photobook-db")},
                                 {QStringLiteral("version"), QStringLiteral("0.4.0")},
                                 {QStringLiteral("api_version"), 1},
                                 {QStringLiteral("setup_required"), false},
                                 {QStringLiteral("video_support"), true},
                                 {QStringLiteral("update"),
                                  QJsonObject{{QStringLiteral("version"), QStringLiteral("0.4.0")},
                                              {QStringLiteral("same_line"), false},
                                              {QStringLiteral("url"),
                                               QStringLiteral("https://github.com/example/releases/tag/v0.4.0")}}}}));
        m_localServer->answer(
            "GET",
            serverUrl + QStringLiteral("/api/v1/server/local"),
            fakes::jsonResponse(200, {{QStringLiteral("library_dir"), QStringLiteral("/srv/photobook-library")}}));
        m_localSettings = std::make_unique<settings::Settings>(m_folder.filePath(QStringLiteral("localrc")));
        m_localSettings->setServerUrl(QUrl(serverUrl));
        m_localConnection = fakes::keptLoginConnection(
            m_localServer, m_localSettings.get(), serverUrl, QStringLiteral("0123456789abcdef0123456789abcdef"));
        m_localConnection->restoreLogin();
    }

    void logInToTheAccountServer()
    {
        const QString serverUrl = QStringLiteral("https://photos.example.org");
        const QString api = serverUrl + QStringLiteral("/api/v1");
        auto server = std::make_shared<fakes::FakeServer>();
        m_accountServer = server;
        server->answer(
            "GET",
            api + QStringLiteral("/namespaces"),
            fakes::jsonResponse(
                200,
                {{QStringLiteral("items"),
                  QJsonArray{fakes::namespaceJson(QStringLiteral("category"), true),
                             fakes::namespaceJson(QStringLiteral("author"), false),
                             fakes::namespaceJson(QStringLiteral("rating"),
                                                  true,
                                                  QJsonArray{QStringLiteral("public"), QStringLiteral("private")}),
                             fakes::namespaceJson(QStringLiteral("album"), false),
                             fakes::namespaceJson(QStringLiteral("character"), false),
                             fakes::namespaceJson(QStringLiteral("meta"), false),
                             fakes::namespaceJson(QStringLiteral("general"), false),
                             fakes::namespaceJson(QStringLiteral("copyright"), false)}}}));
        // Whatever is typed: one tag; asked for owners: one owner
        server->answerWith("GET", api + QStringLiteral("/tags"), [](const server_client::HttpRequest& request) {
            const bool owners =
                QUrlQuery(request.url).queryItemValue(QStringLiteral("namespace")) == QLatin1String("copyright");
            const QString tag =
                owners ? QStringLiteral("copyright:sample_studio") : QStringLiteral("character:sample_hero");
            return fakes::jsonResponse(
                200,
                {{QStringLiteral("items"),
                  QJsonArray{QJsonObject{{QStringLiteral("tag"), tag}, {QStringLiteral("media_count"), 3}}}}});
        });
        // A tab's query: one naming the namespace "weather", which there is not, is refused; any other finds 12
        server->answerWith("GET", api + QStringLiteral("/media"), [](const server_client::HttpRequest& request) {
            if (QUrlQuery(request.url).queryItemValue(QStringLiteral("q")).contains(QStringLiteral("weather:")))
            {
                return fakes::jsonResponse(
                    400,
                    {{QStringLiteral("type"), QStringLiteral("t")},
                     {QStringLiteral("title"), QStringLiteral("Invalid search")},
                     {QStringLiteral("status"), 400},
                     {QStringLiteral("code"), QStringLiteral("invalid_query")},
                     {QStringLiteral("detail"), QStringLiteral("There is no namespace weather.")}});
            }

            return fakes::mediaPageJson({11}, QStringLiteral("more"), 12);
        });
        // Most recently changed first, or by name; a search finds the albums whose tag has a word of it. garden is a
        // photo album.
        server->answerWith("GET", api + QStringLiteral("/albums"), [](const server_client::HttpRequest& request) {
            const QUrlQuery query(request.url);
            QList<QJsonObject> albums{
                fakes::albumJson(QStringLiteral("vacation_2015"), 84, 1234, QStringLiteral("2026-11-22T10:00:00Z")),
                fakes::albumJson(QStringLiteral("garden"), 3, 7, QStringLiteral("2026-11-01T10:00:00Z"))};
            albums[1].insert(QStringLiteral("tags"), QJsonArray{QStringLiteral("category:photo")});
            if (query.queryItemValue(QStringLiteral("sort")) == QLatin1String("name"))
            {
                std::ranges::reverse(albums);
            }

            const QStringList words =
                query.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded).split(u' ', Qt::SkipEmptyParts);
            QJsonArray found;
            for (const QJsonObject& album : albums)
            {
                const QString tag = album.value(QStringLiteral("tag")).toString();
                if (std::ranges::all_of(words, [&tag](const QString& word) { return tag.contains(word); }))
                {
                    found.append(album);
                }
            }

            return fakes::jsonResponse(200, {{QStringLiteral("items"), found}});
        });
        server->answer(
            "GET",
            api + QStringLiteral("/album-tags"),
            fakes::jsonResponse(200,
                                {{QStringLiteral("items"),
                                  QJsonArray{QJsonObject{{QStringLiteral("tag"), QStringLiteral("category:comic")},
                                                         {QStringLiteral("album_count"), 1}}}}}));
        // The albums listed exist; a new one is made as asked
        for (const QString& tag : {QStringLiteral("vacation_2015"), QStringLiteral("garden")})
        {
            server->answer(
                "GET",
                api + QStringLiteral("/albums/") + tag,
                fakes::jsonResponse(200, fakes::albumJson(tag, 3, 7, QStringLiteral("2026-11-01T10:00:00Z"))));
        }

        server->answerWith("POST", api + QStringLiteral("/albums"), [](const server_client::HttpRequest& request) {
            const QString tag = QJsonDocument::fromJson(request.body).object().value(QStringLiteral("tag")).toString();
            return fakes::jsonResponse(201, fakes::albumJson(tag, 0, 0, QStringLiteral("2026-11-01T10:00:00Z")));
        });
        server->answerWith(
            "POST", api + QStringLiteral("/albums/bulk-change"), [](const server_client::HttpRequest& request) {
                const QJsonObject changes = QJsonDocument::fromJson(request.body).object();
                QJsonArray changed;
                for (const QJsonValue& tag : changes.value(QStringLiteral("albums")).toArray())
                {
                    QJsonObject album = fakes::albumJson(tag.toString(), 3, 7, QStringLiteral("2026-11-01T10:00:00Z"));
                    album.insert(QStringLiteral("tags"), changes.value(QStringLiteral("add_tags")));
                    changed.append(album);
                }

                return fakes::jsonResponse(200, {{QStringLiteral("items"), changed}});
            });
        server->answer("GET",
                       api + QStringLiteral("/album-namespaces"),
                       fakes::jsonResponse(200,
                                           {{QStringLiteral("items"),
                                             QJsonArray{fakes::namespaceJson(
                                                 QStringLiteral("category"),
                                                 true,
                                                 QJsonArray{QStringLiteral("comic"), QStringLiteral("portfolio")})}}}));
        const auto tagCount = [](const char* tag, int mediaCount) {
            return QJsonObject{{QStringLiteral("tag"), QString::fromLatin1(tag)},
                               {QStringLiteral("media_count"), mediaCount}};
        };
        server->answer("GET",
                       api + QStringLiteral("/media/5/tag-counts"),
                       fakes::jsonResponse(200,
                                           {{QStringLiteral("items"),
                                             QJsonArray{tagCount("author:sample_artist", 40),
                                                        tagCount("category:photo", 1234),
                                                        tagCount("general:beach_day", 45678),
                                                        tagCount("general:summer", 999),
                                                        tagCount("meta:jpeg", 3100000)}}}));
        // The sample photo's tags as changed: the server applies what it is sent.
        server->answerWith(
            "POST", api + QStringLiteral("/media/bulk-tags"), [](const server_client::HttpRequest& request) {
                const QJsonObject changes = QJsonDocument::fromJson(request.body).object();
                QStringList tags = samplePhotoTags();
                for (const QJsonValue& removed : changes.value(QStringLiteral("remove_tags")).toArray())
                {
                    tags.removeAll(removed.toString());
                }

                for (const QJsonValue& added : changes.value(QStringLiteral("add_tags")).toArray())
                {
                    tags.append(added.toString());
                }

                tags.sort();
                QJsonObject image = fakes::imageJson(5);
                image[QStringLiteral("tags")] = QJsonArray::fromStringList(tags);
                return fakes::jsonResponse(200, {{QStringLiteral("items"), QJsonArray{image}}});
            });
        server->answer(
            "POST",
            api + QStringLiteral("/media/9/stream"),
            fakes::jsonResponse(200,
                                {{QStringLiteral("url"), QStringLiteral("/api/v1/media/9/file?t=1&exp=2&sig=s")},
                                 {QStringLiteral("expires_at"), QStringLiteral("2026-11-28T00:44:17Z")}}));
        server->answer(
            "GET",
            api + QStringLiteral("/media/9/storyboard"),
            fakes::jsonResponse(200,
                                {{QStringLiteral("interval_ms"), 2224},
                                 {QStringLiteral("frame_count"), 100},
                                 {QStringLiteral("frame_width"), 160},
                                 {QStringLiteral("frame_height"), 90},
                                 {QStringLiteral("columns"), 10},
                                 {QStringLiteral("sprite"), QStringLiteral("/api/v1/media/9/storyboard/sprite")}}));

        m_accountSettings = std::make_unique<settings::Settings>(m_folder.filePath(QStringLiteral("accountrc")));
        m_accountSettings->setServerUrl(QUrl(serverUrl));
        m_accountConnection = fakes::keptLoginConnection(server, m_accountSettings.get(), serverUrl);
        m_accountConnection->restoreLogin();  // tests wait until it is logged in
        m_accountNamespaces = std::make_unique<tag_editor::Namespaces>(m_accountConnection.get());
        m_searchSuggestions =
            std::make_unique<tag_editor::SearchSuggestions>(m_accountConnection.get(), m_accountNamespaces.get());
        m_tabQueryCheck = std::make_unique<library::TabQueryCheck>(m_accountConnection.get());
        m_tabQuerySuggestions =
            std::make_unique<tag_editor::SearchSuggestions>(m_accountConnection.get(), m_accountNamespaces.get());
        m_albums = std::make_unique<library::Albums>(m_accountConnection.get(), m_accountSettings.get());
        m_downloader = std::make_unique<downloader::Downloader>(m_accountConnection.get(), m_accountSettings.get());
        m_libraryView = std::make_unique<library::LibraryView>(m_accountSettings.get());
        m_paneTagEditor = std::make_unique<tag_editor::TagEditor>(m_accountConnection.get(), m_accountNamespaces.get());
        m_accountAlbumNamespaces =
            std::make_unique<tag_editor::Namespaces>(m_accountConnection.get(), tag_editor::Namespaces::Kind::Albums);
        m_newAlbumForm =
            std::make_unique<tag_editor::NewAlbumForm>(m_accountConnection.get(), m_accountAlbumNamespaces.get());
        m_bulkAlbumEditor = std::make_unique<tag_editor::BulkAlbumEditor>(
            m_accountConnection.get(), m_accountAlbumNamespaces.get(), m_accountNamespaces.get());
        connect(m_albums.get(), &library::Albums::selectionChanged, this, [this]() {
            m_bulkAlbumEditor->setAlbums(m_albums->selectedAlbums());
        });
        m_albumSearchSuggestions =
            std::make_unique<tag_editor::SearchSuggestions>(m_accountConnection.get(), m_accountAlbumNamespaces.get());
        m_accountUploadTagEditor =
            std::make_unique<tag_editor::UploadTagEditor>(m_accountConnection.get(), m_accountNamespaces.get());
        m_tagPaneLayout = std::make_unique<tag_editor::TagPaneLayout>(m_accountSettings.get(),
                                                                      tag_editor::TagPaneLayout::Pane::Media);
        m_librarySidebarWidth =
            std::make_unique<settings::SidebarWidth>(m_accountSettings.get(), settings::SidebarWidth::Sidebar::Library);
        m_tagPaneWidth =
            std::make_unique<settings::SidebarWidth>(m_accountSettings.get(), settings::SidebarWidth::Sidebar::TagPane);
        m_settingsSidebarWidth = std::make_unique<settings::SidebarWidth>(
            m_accountSettings.get(), settings::SidebarWidth::Sidebar::SettingsPage);
        m_previewPlayer = std::make_unique<video_player::VideoPlayer>(
            m_accountConnection.get(),
            m_accountSettings.get(),
            std::make_unique<video_player::VideoPreview>(std::make_unique<fakes::FakeFrameGrabber>()));
        m_updateSettings = std::make_unique<settings::Settings>(m_folder.filePath(QStringLiteral("updatesrc")));
        m_updateCheck = std::make_unique<updates::UpdateCheck>(
            m_updateSettings.get(), QStringLiteral("0.3.0"), QUrl(QStringLiteral("http://127.0.0.1:9/")));
        m_serverUpdateNotice = std::make_unique<updates::ServerUpdateNotice>(m_updateSettings.get());
    }

    QTemporaryDir m_folder;  // the settings, never the user's own, and the images to upload
    std::unique_ptr<settings::Settings> m_settings;
    std::unique_ptr<connection::Connection> m_connection;
    std::unique_ptr<viewer::Viewer> m_viewer;
    std::unique_ptr<tag_editor::Namespaces> m_namespaces;
    std::unique_ptr<tag_editor::TagEditor> m_tagEditor;
    std::unique_ptr<tag_editor::UploadTagEditor> m_uploadTagEditor;
    std::unique_ptr<tag_editor::UploadTagEditor> m_accountUploadTagEditor;
    std::shared_ptr<fakes::TrashCan> m_trashCan = std::make_shared<fakes::TrashCan>();
    std::unique_ptr<uploader::Uploader> m_uploader;
    std::unique_ptr<video_player::VideoPlayer> m_videoPlayer;
    std::unique_ptr<viewer::Navigator> m_navigator;
    std::unique_ptr<viewer::Slideshow> m_slideshow;
    std::unique_ptr<viewer::ViewTransform> m_viewTransform = std::make_unique<viewer::ViewTransform>();
    std::unique_ptr<media_actions::MediaActions> m_mediaActions;
    std::shared_ptr<fakes::FakeServer> m_deleterServer = std::make_shared<fakes::FakeServer>();
    std::unique_ptr<settings::Settings> m_deleterSettings;
    std::unique_ptr<connection::Connection> m_deleterConnection;
    std::unique_ptr<library::Library> m_albumMedia;
    std::unique_ptr<library::Variants> m_variants;
    std::unique_ptr<tag_editor::Namespaces> m_deleterNamespaces;
    std::unique_ptr<tag_editor::Namespaces> m_albumNamespaces;
    std::unique_ptr<tag_editor::AlbumEditor> m_albumEditor;
    std::unique_ptr<video_player::VideoPlayer> m_previewPlayer;
    std::shared_ptr<fakes::FakeServer> m_accountServer;
    std::unique_ptr<settings::Settings> m_accountSettings;
    std::unique_ptr<connection::Connection> m_accountConnection;
    std::shared_ptr<fakes::FakeServer> m_localServer = std::make_shared<fakes::FakeServer>();
    std::unique_ptr<settings::Settings> m_localSettings;
    std::unique_ptr<connection::Connection> m_localConnection;
    std::unique_ptr<tag_editor::Namespaces> m_accountNamespaces;
    std::unique_ptr<tag_editor::SearchSuggestions> m_searchSuggestions;
    std::unique_ptr<library::TabQueryCheck> m_tabQueryCheck;
    std::unique_ptr<tag_editor::SearchSuggestions> m_tabQuerySuggestions;
    std::unique_ptr<library::Albums> m_albums;
    std::unique_ptr<downloader::Downloader> m_downloader;
    std::unique_ptr<library::LibraryView> m_libraryView;
    std::unique_ptr<tag_editor::TagEditor> m_paneTagEditor;
    std::unique_ptr<tag_editor::TagPaneLayout> m_tagPaneLayout;
    std::unique_ptr<settings::SidebarWidth> m_librarySidebarWidth;
    std::unique_ptr<settings::SidebarWidth> m_tagPaneWidth;
    std::unique_ptr<settings::SidebarWidth> m_settingsSidebarWidth;
    std::unique_ptr<tag_editor::Namespaces> m_accountAlbumNamespaces;
    std::unique_ptr<tag_editor::BulkAlbumEditor> m_bulkAlbumEditor;
    std::unique_ptr<tag_editor::NewAlbumForm> m_newAlbumForm;
    std::unique_ptr<tag_editor::SearchSuggestions> m_albumSearchSuggestions;
    std::unique_ptr<settings::Settings> m_updateSettings;
    std::unique_ptr<updates::UpdateCheck> m_updateCheck;
    std::unique_ptr<updates::ServerUpdateNotice> m_serverUpdateNotice;
};

}  // namespace photobook::tests
