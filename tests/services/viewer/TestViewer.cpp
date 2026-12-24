/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <KLocalizedString>
#include <QSignalSpy>
#include <QTest>
#include <QTimeZone>

#include "Viewer.hpp"
#include "fakes/FakeMediaLoader.hpp"

namespace
{

using photobook::fakes::FakeMediaLoader;
using photobook::local_media::MediaInfo;
using photobook::local_media::MediaLoadError;

MediaInfo landscapePhoto()
{
    MediaInfo imageInfo;
    imageInfo.filePath = QStringLiteral("/photos/beach.jpg");
    imageInfo.displaySize = QSize(4000, 3000);
    imageInfo.mimeType = QStringLiteral("image/jpeg");
    return imageInfo;
}

MediaInfo localVideo()
{
    MediaInfo videoInfo;
    videoInfo.filePath = QStringLiteral("/videos/waves.mp4");
    videoInfo.mimeType = QStringLiteral("video/mp4");
    videoInfo.video = true;
    return videoInfo;
}

const QUrl serverFileUrl(QStringLiteral("https://photos.example.org/api/v1/media/5/file"));

// As the library gives it: portrait, with tags sorted by namespace
photobook::viewer::Viewer::MediaDetails libraryPhoto()
{
    photobook::viewer::Viewer::MediaDetails details;
    details.fileName = QStringLiteral("beach.jpg");
    details.displaySize = QSize(3000, 4000);
    details.mimeType = QStringLiteral("image/jpeg");
    details.fileSize = 3100000;
    details.takenAt = QDateTime(QDate(2025, 7, 14), QTime(18, 3));
    details.takenAtSource = photobook::viewer::Viewer::TakenAtSource::FileDate;
    details.importedAt = QDateTime(QDate(2026, 11, 15), QTime(19, 22), QTimeZone::UTC);
    details.location = QStringLiteral("photo/sample_artist/2025/beach_aaaaaaaa.jpg");
    return details;
}

}  // namespace

namespace photobook::viewer
{

class TestViewer : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void startsWithoutImage();
    void opensImage();
    void reportsAnimatedImage();
    void showsErrorWhenImageCannotBeOpened();
    void clearsErrorWhenNextImageOpens();
    void showsAnImageOnItsWayUntilItOpens();
    void showsWhyAnImageOnItsWayFailed();
    void showsNothingWhenLoadingStops();
    void notifiesOncePerOpen();
    void readsTheFileAgain();

    void opensServerImage();
    void knowsWhenItShowsAVideosPoster();
    void mayAnimateServerImages_data();
    void mayAnimateServerImages();
    void clearsErrorWhenServerImageOpens();

    void opensALocalVideo();
    void learnsTheSizeOfALocalVideoFromThePlayer();
    void keepsTheSizeOfEverythingElse();

    void givesTheDetailsOfALocalFile();
    void knowsWhenALocalFileHasNoDate();
    void givesTheDetailsOfALibraryImage();
    void namesTheCameraAndTheSoftware();
    void leavesOutFirmwareOnlyBesideACamera();
    void forgetsTheDetailsWhenAnImageCannotBeOpened();
    void updatesTheDetailsWithoutReopening();

private:
    std::unique_ptr<Viewer> m_viewer;
    FakeMediaLoader* m_mediaLoader = nullptr;  // owned by m_viewer
};

void TestViewer::initTestCase()
{
    KLocalizedString::setApplicationDomain("photobook");
}

void TestViewer::init()
{
    auto mediaLoader = std::make_unique<FakeMediaLoader>();
    m_mediaLoader = mediaLoader.get();
    m_viewer = std::make_unique<Viewer>(std::move(mediaLoader));
}

void TestViewer::startsWithoutImage()
{
    QVERIFY(!m_viewer->hasMedia());
    QVERIFY(m_viewer->mediaSource().isEmpty());
    QVERIFY(m_viewer->errorMessage().isEmpty());
}

void TestViewer::opensImage()
{
    m_mediaLoader->nextResult = landscapePhoto();

    m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));

    QCOMPARE(m_mediaLoader->requestedPaths, QStringList{QStringLiteral("/photos/beach.jpg")});
    QVERIFY(m_viewer->hasMedia());
    QCOMPARE(m_viewer->fileName(), QStringLiteral("beach.jpg"));
    QCOMPARE(m_viewer->mediaSource(), QUrl(QStringLiteral("file:///photos/beach.jpg")));
    QCOMPARE(m_viewer->mediaDisplaySize(), QSize(4000, 3000));
    QVERIFY(!m_viewer->imageAnimated());
    QVERIFY(m_viewer->errorMessage().isEmpty());
}

// E.g. a dropped web image
void TestViewer::showsAnImageOnItsWayUntilItOpens()
{
    m_mediaLoader->nextResult = landscapePhoto();
    m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));
    QSignalSpy changed(m_viewer.get(), &Viewer::currentMediaChanged);

    m_viewer->showLoading(QStringLiteral("lake.png"));

    QVERIFY(m_viewer->isLoading());
    QVERIFY(!m_viewer->hasMedia());
    QCOMPARE(m_viewer->fileName(), QStringLiteral("lake.png"));
    QCOMPARE(changed.count(), 1);

    m_viewer->openFile(QStringLiteral("/cache/dropped/lake.png"));

    QVERIFY(!m_viewer->isLoading());
    QVERIFY(m_viewer->hasMedia());
}

void TestViewer::showsWhyAnImageOnItsWayFailed()
{
    m_viewer->showLoading(QStringLiteral("lake.png"));

    m_viewer->showFailure(QStringLiteral("lake.png"), QStringLiteral("The dropped address is not a photo or video."));

    QVERIFY(!m_viewer->isLoading());
    QVERIFY(!m_viewer->hasMedia());
    QCOMPARE(m_viewer->fileName(), QStringLiteral("lake.png"));
    QCOMPARE(m_viewer->errorMessage(), QStringLiteral("The dropped address is not a photo or video."));
}

void TestViewer::showsNothingWhenLoadingStops()
{
    m_viewer->showLoading(QStringLiteral("lake.png"));

    m_viewer->stopLoading();

    QVERIFY(!m_viewer->isLoading());
    QVERIFY(!m_viewer->hasMedia());
    QVERIFY(m_viewer->errorMessage().isEmpty());
}

// After a rotation was saved into the file: a portrait now
void TestViewer::readsTheFileAgain()
{
    m_mediaLoader->nextResult = landscapePhoto();
    m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));
    MediaInfo turned = landscapePhoto();
    turned.displaySize = QSize(3000, 4000);
    m_mediaLoader->nextResult = turned;
    QSignalSpy fileChanged(m_viewer.get(), &Viewer::imageFileChanged);
    QSignalSpy imageChanged(m_viewer.get(), &Viewer::currentMediaChanged);

    m_viewer->reloadImage();

    QCOMPARE(m_viewer->mediaDisplaySize(), QSize(3000, 4000));
    QCOMPARE(m_viewer->mediaSource(), QUrl(QStringLiteral("file:///photos/beach.jpg")));
    QCOMPARE(imageChanged.size(), 1);  // the view starts anew: fitted, not rotated
    QCOMPARE(fileChanged.size(), 1);
    QCOMPARE(m_mediaLoader->requestedPaths.size(), 2);
}

void TestViewer::reportsAnimatedImage()
{
    MediaInfo animation = landscapePhoto();
    animation.animated = true;
    m_mediaLoader->nextResult = animation;

    m_viewer->openFile(QStringLiteral("/photos/waves.gif"));

    QVERIFY(m_viewer->imageAnimated());
}

void TestViewer::showsErrorWhenImageCannotBeOpened()
{
    m_mediaLoader->nextResult = std::unexpected(MediaLoadError::UnsupportedFormat);

    m_viewer->openFile(QStringLiteral("/documents/notes.txt"));

    QVERIFY(!m_viewer->hasMedia());
    QCOMPARE(m_viewer->fileName(), QStringLiteral("notes.txt"));
    QVERIFY(m_viewer->mediaSource().isEmpty());
    QCOMPARE(m_viewer->errorMessage(), local_media::describeError(MediaLoadError::UnsupportedFormat));
}

void TestViewer::clearsErrorWhenNextImageOpens()
{
    m_mediaLoader->nextResult = std::unexpected(MediaLoadError::FileNotFound);
    m_viewer->openFile(QStringLiteral("/photos/missing.jpg"));
    m_mediaLoader->nextResult = landscapePhoto();

    m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));

    QVERIFY(m_viewer->hasMedia());
    QVERIFY(m_viewer->errorMessage().isEmpty());
}

void TestViewer::notifiesOncePerOpen()
{
    QSignalSpy changeSpy(m_viewer.get(), &Viewer::currentMediaChanged);
    m_mediaLoader->nextResult = landscapePhoto();

    m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));

    QCOMPARE(changeSpy.count(), 1);
}

// A video shows as its poster frame; the viewer page plays the video over it.
void TestViewer::knowsWhenItShowsAVideosPoster()
{
    Viewer::MediaDetails video = libraryPhoto();
    video.fileName = QStringLiteral("waves.mp4");
    video.video = true;
    QSignalSpy changes(m_viewer.get(), &Viewer::currentMediaChanged);

    m_viewer->openServerMedia(serverFileUrl, video);

    QVERIFY(m_viewer->isVideo());
    QCOMPARE(changes.count(), 1);
    m_viewer->openServerMedia(serverFileUrl, libraryPhoto());
    QVERIFY(!m_viewer->isVideo());
    m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));
    QVERIFY(!m_viewer->isVideo());
}

void TestViewer::opensServerImage()
{
    QSignalSpy changeSpy(m_viewer.get(), &Viewer::currentMediaChanged);

    m_viewer->openServerMedia(serverFileUrl, libraryPhoto());

    QVERIFY(m_mediaLoader->requestedPaths.isEmpty());  // nothing on this computer
    QVERIFY(m_viewer->hasMedia());
    QCOMPARE(m_viewer->fileName(), QStringLiteral("beach.jpg"));
    QCOMPARE(m_viewer->mediaSource(), serverFileUrl);
    QCOMPARE(m_viewer->mediaDisplaySize(), QSize(3000, 4000));
    QVERIFY(!m_viewer->imageAnimated());
    QCOMPARE(changeSpy.count(), 1);
}

void TestViewer::mayAnimateServerImages_data()
{
    QTest::addColumn<QString>("mimeType");
    QTest::addColumn<bool>("animated");

    QTest::newRow("GIF") << QStringLiteral("image/gif") << true;
    QTest::newRow("WebP") << QStringLiteral("image/webp") << true;
    QTest::newRow("JPEG") << QStringLiteral("image/jpeg") << false;
    QTest::newRow("PNG") << QStringLiteral("image/png") << false;
}

void TestViewer::mayAnimateServerImages()
{
    QFETCH(QString, mimeType);
    QFETCH(bool, animated);
    Viewer::MediaDetails details = libraryPhoto();
    details.mimeType = mimeType;

    m_viewer->openServerMedia(serverFileUrl, details);

    QCOMPARE(m_viewer->imageAnimated(), animated);
}

void TestViewer::clearsErrorWhenServerImageOpens()
{
    m_mediaLoader->nextResult = std::unexpected(MediaLoadError::FileNotFound);
    m_viewer->openFile(QStringLiteral("/photos/missing.jpg"));

    m_viewer->openServerMedia(serverFileUrl, libraryPhoto());

    QVERIFY(m_viewer->hasMedia());
    QVERIFY(m_viewer->errorMessage().isEmpty());
}

// Played from the file, without a poster
void TestViewer::opensALocalVideo()
{
    m_mediaLoader->nextResult = localVideo();

    m_viewer->openFile(QStringLiteral("/videos/waves.mp4"));

    QVERIFY(m_viewer->hasMedia());
    QVERIFY(m_viewer->isVideo());
    QVERIFY(!m_viewer->isFromLibrary());
    QCOMPARE(m_viewer->mediaSource(), QUrl::fromLocalFile(QStringLiteral("/videos/waves.mp4")));
    QCOMPARE(m_viewer->fileName(), QStringLiteral("waves.mp4"));
    QCOMPARE(m_viewer->mimeType(), QStringLiteral("video/mp4"));
    QVERIFY(m_viewer->mediaDisplaySize().isEmpty());
    QVERIFY(m_viewer->errorMessage().isEmpty());
}

void TestViewer::learnsTheSizeOfALocalVideoFromThePlayer()
{
    m_mediaLoader->nextResult = localVideo();
    m_viewer->openFile(QStringLiteral("/videos/waves.mp4"));
    QSignalSpy imageChanged(m_viewer.get(), &Viewer::currentMediaChanged);
    QSignalSpy detailsChanged(m_viewer.get(), &Viewer::detailsChanged);

    m_viewer->setVideoDisplaySize(QSize(1080, 1920));

    QCOMPARE(m_viewer->mediaDisplaySize(), QSize(1080, 1920));
    QCOMPARE(imageChanged.count(), 1);  // the view fits the video
    QCOMPARE(detailsChanged.count(), 1);
    m_viewer->setVideoDisplaySize(QSize(1080, 1920));  // the player opened it again, e.g. back on the page
    QCOMPARE(imageChanged.count(), 1);                 // the user's zoom stays
}

// Their sizes are known: the player's answer for a video left behind must not change them.
void TestViewer::keepsTheSizeOfEverythingElse()
{
    Viewer::MediaDetails libraryVideo = libraryPhoto();
    libraryVideo.video = true;
    m_viewer->openServerMedia(serverFileUrl, libraryVideo);
    QSignalSpy imageChanged(m_viewer.get(), &Viewer::currentMediaChanged);
    m_viewer->setVideoDisplaySize(QSize(640, 360));
    QCOMPARE(m_viewer->mediaDisplaySize(), QSize(3000, 4000));

    m_mediaLoader->nextResult = landscapePhoto();
    m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));
    m_viewer->setVideoDisplaySize(QSize(640, 360));
    QCOMPARE(m_viewer->mediaDisplaySize(), QSize(4000, 3000));

    m_mediaLoader->nextResult = localVideo();
    m_viewer->openFile(QStringLiteral("/videos/waves.mp4"));
    m_viewer->setVideoDisplaySize(QSize());
    QVERIFY(m_viewer->mediaDisplaySize().isEmpty());
    QCOMPARE(imageChanged.count(), 2);  // the two opens only
}

void TestViewer::givesTheDetailsOfALocalFile()
{
    MediaInfo photo = landscapePhoto();
    photo.captureDate = QDateTime(QDate(2025, 7, 14), QTime(18, 3));
    photo.cameraMake = QStringLiteral("Sample");
    photo.cameraModel = QStringLiteral("Model 6");
    photo.software = QStringLiteral("Sample Editor 6.7");
    m_mediaLoader->nextResult = photo;

    m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));

    QVERIFY(!m_viewer->isFromLibrary());
    QCOMPARE(m_viewer->mimeType(), QStringLiteral("image/jpeg"));
    QCOMPARE(m_viewer->takenAt(), photo.captureDate);
    QCOMPARE(m_viewer->takenAtSource(), Viewer::TakenAtSource::Taken);
    QCOMPARE(m_viewer->camera(), QStringLiteral("Sample Model 6"));
    QCOMPARE(m_viewer->software(), QStringLiteral("Sample Editor 6.7"));
    QVERIFY(!m_viewer->importedAt().isValid());
    QCOMPARE(m_viewer->location(), QStringLiteral("/photos"));
}

void TestViewer::knowsWhenALocalFileHasNoDate()
{
    m_mediaLoader->nextResult = landscapePhoto();

    m_viewer->openFile(QStringLiteral("/photos/beach.jpg"));

    QVERIFY(!m_viewer->takenAt().isValid());
    QCOMPARE(m_viewer->takenAtSource(), Viewer::TakenAtSource::Unknown);
}

void TestViewer::givesTheDetailsOfALibraryImage()
{
    m_viewer->openServerMedia(serverFileUrl, libraryPhoto());

    QVERIFY(m_viewer->isFromLibrary());
    QCOMPARE(m_viewer->fileSize(), Q_INT64_C(3100000));
    QCOMPARE(m_viewer->takenAtSource(), Viewer::TakenAtSource::FileDate);
    QCOMPARE(m_viewer->importedAt(), QDateTime(QDate(2026, 11, 15), QTime(19, 22), QTimeZone::UTC));
    QCOMPARE(m_viewer->location(), QStringLiteral("photo/sample_artist/2025/beach_aaaaaaaa.jpg"));
}

void TestViewer::namesTheCameraAndTheSoftware()
{
    m_viewer->openServerMedia(serverFileUrl, libraryPhoto());
    QCOMPARE(m_viewer->camera(), QString());
    QCOMPARE(m_viewer->software(), QString());

    Viewer::MediaDetails edited = libraryPhoto();
    edited.cameraMake = QStringLiteral("Canon");
    edited.cameraModel = QStringLiteral("Canon EOS 6D");
    edited.software = QStringLiteral("Sample Editor 6.7");
    m_viewer->openServerMedia(serverFileUrl, edited);

    QCOMPARE(m_viewer->camera(), QStringLiteral("Canon EOS 6D"));
    QCOMPARE(m_viewer->software(), QStringLiteral("Sample Editor 6.7"));
}

void TestViewer::leavesOutFirmwareOnlyBesideACamera()
{
    Viewer::MediaDetails details = libraryPhoto();
    details.software = QStringLiteral("S928BXXU3AXH7");
    m_viewer->openServerMedia(serverFileUrl, details);
    QCOMPARE(m_viewer->software(), QStringLiteral("S928BXXU3AXH7"));

    details.cameraModel = QStringLiteral("Galaxy S24 Ultra");
    m_viewer->openServerMedia(serverFileUrl, details);

    QCOMPARE(m_viewer->software(), QString());
}

void TestViewer::forgetsTheDetailsWhenAnImageCannotBeOpened()
{
    m_viewer->openServerMedia(serverFileUrl, libraryPhoto());
    m_mediaLoader->nextResult = std::unexpected(MediaLoadError::FileNotFound);

    m_viewer->openFile(QStringLiteral("/photos/missing.jpg"));

    QVERIFY(!m_viewer->isFromLibrary());
    QVERIFY(m_viewer->location().isEmpty());
}

// After a tag change the image stays as it is on screen; only its details change.
void TestViewer::updatesTheDetailsWithoutReopening()
{
    m_viewer->openServerMedia(serverFileUrl, libraryPhoto());
    QSignalSpy imageChanged(m_viewer.get(), &Viewer::currentMediaChanged);
    QSignalSpy detailsChanged(m_viewer.get(), &Viewer::detailsChanged);
    Viewer::MediaDetails retagged = libraryPhoto();
    retagged.location = QStringLiteral("photo/sunset_aaaaaaaa.jpg");

    m_viewer->updateDetails(retagged);

    QCOMPARE(imageChanged.count(), 0);
    QCOMPARE(detailsChanged.count(), 1);
    QCOMPARE(m_viewer->location(), QStringLiteral("photo/sunset_aaaaaaaa.jpg"));
}

}  // namespace photobook::viewer

QTEST_GUILESS_MAIN(photobook::viewer::TestViewer)

#include "TestViewer.moc"
