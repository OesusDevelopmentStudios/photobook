/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "Navigator.hpp"
#include "fakes/FakeFolderScanner.hpp"
#include "fakes/WebServer.hpp"

namespace
{

using photobook::fakes::FakeFolderScanner;
using photobook::local_media::SortOrder;

const QString holidayFolder = QStringLiteral("/photos/holiday");
const QStringList holidayImages{
    QStringLiteral("/photos/holiday/beach.jpg"),
    QStringLiteral("/photos/holiday/hotel.jpg"),
    QStringLiteral("/photos/holiday/sunset.jpg"),
};

const QString petsFolder = QStringLiteral("/photos/pets");
const QStringList petImages{QStringLiteral("/photos/pets/cat.jpg"), QStringLiteral("/photos/pets/dog.jpg")};

const QString emptyFolder = QStringLiteral("/photos/empty");

const QString singleImageFolder = QStringLiteral("/photos/single");
const QString singleImage = QStringLiteral("/photos/single/only.jpg");

}  // namespace

namespace photobook::viewer
{

class TestNavigator : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void startsWithoutPosition();
    void requestsOpenedImageAtOnce();
    void findsPositionWhenFolderIsListed();
    void goesToNextAndPrevious();
    void stopsAtEnds();
    void disablesNavigationForImageNotInListing();
    void doesNotListSameFolderAgain();
    void ignoresListingOfPreviousFolder();

    void listsInChosenOrder();
    void changingOrderListsAgainAndKeepsImage();
    void sameOrderDoesNotListAgain();
    void wrapsAroundWhenEnabled();
    void singleImageDoesNotWrapAround();

    void opensAFolderAtItsFirstImage();
    void opensAFolderInTheChosenOrder();
    void reportsAFolderWithoutImages();
    void anImageOpenedMeanwhileWinsOverTheFolder();
    void opensADroppedFolderAtItsFirstImage();
    void opensTheFirstDroppedItemItCanRead();
    void fetchesADroppedWebImageAndShowsItAlone();
    void saysWhyADroppedAddressCannotBeShown();
    void stopsLoadingWhenSomethingElseOpens();
    void prefersADroppedFileToAWebAddress();

    void clearForgetsTheFolder();
    void clearIgnoresAListingOnItsWay();
    void clearedSortingChangeListsNothing();
    void opensTheSameFolderAgainAfterClear();

    void showsTheNextFileWhenTheShownOneIsTrashed();
    void showsThePreviousFileAtTheEnd();
    void keepsTheFileWhenAnotherIsTrashed();
    void saysWhenTheFolderHasNoFileLeft();
    void takesTrashedFilesOutOfTheListingStillOnItsWay();
    void saysNothingIsLeftOnceTheListingIsIn();
    void opensAFolderAtItsFirstFileNotTrashed();
    void keepsTrashedFilesOutWhenTheOrderChanges();
    void forgetsTrashedFilesWhenTheirListingIsNotTaken();
    void forgetsTrashedFilesOnceTheListingIsIn();

private:
    void openAndWaitForListing(const QString& filePath);
    void useWebFetcher();
    void waitForListing();

    std::unique_ptr<fakes::WebServer> m_web;
    std::unique_ptr<QTemporaryDir> m_droppedFolder;
    std::unique_ptr<local_media::WebMediaFetcher> m_webFetcher;
    std::unique_ptr<Navigator> m_navigator;
    FakeFolderScanner* m_folderScanner = nullptr;  // owned by m_navigator
};

void TestNavigator::init()
{
    auto folderScanner = std::make_unique<FakeFolderScanner>();
    folderScanner->listings.insert(holidayFolder, holidayImages);
    folderScanner->listings.insert(petsFolder, petImages);
    folderScanner->listings.insert(singleImageFolder, {singleImage});
    folderScanner->listings.insert(emptyFolder, {});
    m_folderScanner = folderScanner.get();
    m_navigator = std::make_unique<Navigator>(std::move(folderScanner));
}

void TestNavigator::cleanup()
{
    m_folderScanner->gate.release(FakeFolderScanner::openGate);  // never leave a background listing blocked
}

// Dropped items are on disk, so these use a real folder; its listing is the fake scanner's.
void TestNavigator::opensADroppedFolderAtItsFirstImage()
{
    QTemporaryDir folder;
    QVERIFY(QDir(folder.path()).mkdir(QStringLiteral("holiday")));
    const QString holiday = folder.filePath(QStringLiteral("holiday"));
    m_folderScanner->listings.insert(holiday, {holiday + QStringLiteral("/beach.jpg")});
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    QCOMPARE(m_navigator->openDropped({QUrl::fromLocalFile(holiday)}), 0);

    QTRY_COMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), holiday + QStringLiteral("/beach.jpg"));
}

// A web address or another app's document comes first here; the file after it opens, with its folder to step through.
void TestNavigator::opensTheFirstDroppedItemItCanRead()
{
    QTemporaryDir folder;
    const QString sunset = folder.filePath(QStringLiteral("sunset.jpg"));
    const QString lake = folder.filePath(QStringLiteral("lake.jpg"));
    for (const QString& path : {sunset, lake})
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }

    m_folderScanner->listings.insert(folder.path(), {lake, sunset});
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    const int unreadable =
        m_navigator->openDropped({QUrl(QStringLiteral("https://example.org/lake.jpg")),
                                  QUrl::fromLocalFile(QStringLiteral("/run/user/1000/doc/a1b2c3/x.jpg")),
                                  QUrl::fromLocalFile(sunset),
                                  QUrl::fromLocalFile(lake)});

    QCOMPARE(unreadable, 2);
    QCOMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), sunset);
    waitForListing();
    QCOMPARE(m_navigator->mediaCount(), 2);
    QCOMPARE(m_navigator->currentIndex(), 1);
}

// The navigator of init(), with a fetcher of dropped web images and a web server
void TestNavigator::useWebFetcher()
{
    m_web = std::make_unique<fakes::WebServer>();
    m_droppedFolder = std::make_unique<QTemporaryDir>();
    m_webFetcher = std::make_unique<local_media::WebMediaFetcher>(m_droppedFolder->path());
    auto folderScanner = std::make_unique<FakeFolderScanner>();
    folderScanner->listings.insert(holidayFolder, holidayImages);
    m_folderScanner = folderScanner.get();
    m_navigator = std::make_unique<Navigator>(std::move(folderScanner), m_webFetcher.get());
}

// The fetcher's folder holds every image dropped since the start, so there is nothing to step to.
void TestNavigator::fetchesADroppedWebImageAndShowsItAlone()
{
    useWebFetcher();
    m_web->answers.insert("/art/lake.png", fakes::webAnswer("image/png", "png"));
    QSignalSpy loading(m_navigator.get(), &Navigator::webMediaLoading);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    QCOMPARE(m_navigator->openDropped({m_web->url(QStringLiteral("/art/lake.png"))}), 0);

    QCOMPARE(loading.count(), 1);
    QCOMPARE(loading.first().first().toString(), QStringLiteral("lake.png"));
    QTRY_COMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), m_droppedFolder->filePath(QStringLiteral("lake.png")));
    QCOMPARE(m_navigator->mediaCount(), 1);
    QCOMPARE(m_navigator->currentIndex(), 0);
    QVERIFY(!m_navigator->canGoToNext());
}

void TestNavigator::saysWhyADroppedAddressCannotBeShown()
{
    useWebFetcher();
    m_web->answers.insert("/gallery", fakes::webAnswer("text/html", "<html></html>"));
    QSignalSpy failed(m_navigator.get(), &Navigator::webMediaFailed);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->openDropped({m_web->url(QStringLiteral("/gallery"))});

    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("gallery"));
    QCOMPARE(failed.first().at(1).toString(), QStringLiteral("The dropped address is not a photo or video."));
    QCOMPARE(requestSpy.count(), 0);
}

// E.g. the viewer shows another file before the image has come
void TestNavigator::stopsLoadingWhenSomethingElseOpens()
{
    useWebFetcher();
    m_web->holdOpen = true;
    m_web->answers.insert("/slow.png", "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nContent-Length: 50\r\n\r\nfirst");
    QSignalSpy failed(m_navigator.get(), &Navigator::webMediaFailed);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);
    m_navigator->openDropped({m_web->url(QStringLiteral("/slow.png"))});
    QTRY_VERIFY(QFileInfo::exists(m_droppedFolder->filePath(QStringLiteral("slow.png.part"))));

    m_navigator->openFile(holidayImages.at(0));

    QTRY_VERIFY(!QFileInfo::exists(m_droppedFolder->filePath(QStringLiteral("slow.png.part"))));
    QTest::qWait(50);
    QCOMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), holidayImages.at(0));
    QCOMPARE(failed.count(), 0);  // a stop is no failure
}

void TestNavigator::prefersADroppedFileToAWebAddress()
{
    useWebFetcher();
    QTemporaryDir folder;
    const QString sunset = folder.filePath(QStringLiteral("sunset.jpg"));
    QFile file(sunset);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QSignalSpy loading(m_navigator.get(), &Navigator::webMediaLoading);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->openDropped({m_web->url(QStringLiteral("/art/lake.png")), QUrl::fromLocalFile(sunset)});

    QCOMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), sunset);
    QCOMPARE(loading.count(), 0);
    QVERIFY(m_web->requests.isEmpty());
}

// E.g. moved to the trash: the next one takes its place, as in a file manager.
void TestNavigator::showsTheNextFileWhenTheShownOneIsTrashed()
{
    openAndWaitForListing(holidayImages.at(1));
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->removeFile(holidayImages.at(1));

    QCOMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), holidayImages.at(2));
    QCOMPARE(m_navigator->currentIndex(), 1);
    QCOMPARE(m_navigator->mediaCount(), 2);
}

void TestNavigator::showsThePreviousFileAtTheEnd()
{
    openAndWaitForListing(holidayImages.at(2));
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->removeFile(holidayImages.at(2));

    QCOMPARE(requestSpy.first().first().toString(), holidayImages.at(1));
    QVERIFY(!m_navigator->canGoToNext());
}

void TestNavigator::keepsTheFileWhenAnotherIsTrashed()
{
    openAndWaitForListing(holidayImages.at(2));
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->removeFile(holidayImages.at(0));

    QVERIFY(requestSpy.isEmpty());
    QCOMPARE(m_navigator->currentIndex(), 1);
    QCOMPARE(m_navigator->mediaCount(), 2);
}

void TestNavigator::saysWhenTheFolderHasNoFileLeft()
{
    openAndWaitForListing(singleImage);
    QSignalSpy nothingLeft(m_navigator.get(), &Navigator::nothingLeftToShow);

    m_navigator->removeFile(singleImage);

    QCOMPARE(nothingLeft.count(), 1);
    QCOMPARE(m_navigator->currentIndex(), -1);
}

// Trashed before the folder's listing came, which may still have them: the shown one's place is taken once it is in.
void TestNavigator::takesTrashedFilesOutOfTheListingStillOnItsWay()
{
    m_folderScanner->gate.acquire(FakeFolderScanner::openGate);
    m_navigator->openFile(holidayImages.at(1));
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);
    QSignalSpy nothingLeft(m_navigator.get(), &Navigator::nothingLeftToShow);

    m_navigator->removeFile(holidayImages.at(1));
    m_navigator->removeFile(holidayImages.at(0));

    QVERIFY(requestSpy.isEmpty());
    m_folderScanner->gate.release(FakeFolderScanner::openGate);
    QTRY_COMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), holidayImages.at(2));
    QCOMPARE(m_navigator->currentIndex(), 0);
    QCOMPARE(m_navigator->mediaCount(), 1);
    QVERIFY(nothingLeft.isEmpty());
}

void TestNavigator::saysNothingIsLeftOnceTheListingIsIn()
{
    m_folderScanner->gate.acquire(FakeFolderScanner::openGate);
    m_navigator->openFile(singleImage);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);
    QSignalSpy nothingLeft(m_navigator.get(), &Navigator::nothingLeftToShow);

    m_navigator->removeFile(singleImage);

    QVERIFY(nothingLeft.isEmpty());
    m_folderScanner->gate.release(FakeFolderScanner::openGate);
    QTRY_COMPARE(nothingLeft.count(), 1);
    QTest::qWait(20);
    QVERIFY(requestSpy.isEmpty());
    QCOMPARE(m_navigator->currentIndex(), -1);
}

void TestNavigator::opensAFolderAtItsFirstFileNotTrashed()
{
    m_folderScanner->gate.acquire(FakeFolderScanner::openGate);
    m_navigator->openFolder(holidayFolder);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->removeFile(holidayImages.at(0));
    m_folderScanner->gate.release(FakeFolderScanner::openGate);

    QTRY_COMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), holidayImages.at(1));
    QCOMPARE(m_navigator->mediaCount(), 2);
}

void TestNavigator::keepsTrashedFilesOutWhenTheOrderChanges()
{
    m_folderScanner->gate.acquire(FakeFolderScanner::openGate);
    m_navigator->openFile(holidayImages.at(1));
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->removeFile(holidayImages.at(1));
    m_navigator->setSorting({SortOrder::Date});  // sunset, hotel, beach
    m_folderScanner->gate.release(FakeFolderScanner::openGate);

    QTRY_COMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), holidayImages.at(0));
    QCOMPARE(m_navigator->mediaCount(), 2);
}

// The trashed file is back (restored from the trash) and opened later: it stays.
void TestNavigator::forgetsTrashedFilesWhenTheirListingIsNotTaken()
{
    m_folderScanner->gate.acquire(FakeFolderScanner::openGate);
    m_navigator->openFile(holidayImages.at(1));
    m_navigator->removeFile(holidayImages.at(0));
    m_navigator->clear();
    m_folderScanner->gate.release(FakeFolderScanner::openGate);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    openAndWaitForListing(holidayImages.at(0));

    QCOMPARE(requestSpy.count(), 1);  // only the opened one
    QCOMPARE(m_navigator->currentIndex(), 0);
    QCOMPARE(m_navigator->mediaCount(), 3);
}

void TestNavigator::forgetsTrashedFilesOnceTheListingIsIn()
{
    m_folderScanner->gate.acquire(FakeFolderScanner::openGate);
    m_navigator->openFile(holidayImages.at(1));
    m_navigator->removeFile(holidayImages.at(0));
    m_folderScanner->gate.release(FakeFolderScanner::openGate);
    QTRY_COMPARE(m_navigator->mediaCount(), 2);

    m_navigator->setSorting({SortOrder::Date});  // beach.jpg is back by now
    waitForListing();

    QCOMPARE(m_navigator->mediaCount(), 3);
}

void TestNavigator::startsWithoutPosition()
{
    QCOMPARE(m_navigator->currentIndex(), -1);
    QCOMPARE(m_navigator->mediaCount(), 0);
    QVERIFY(!m_navigator->canGoToPrevious());
    QVERIFY(!m_navigator->canGoToNext());
}

void TestNavigator::requestsOpenedImageAtOnce()
{
    m_folderScanner->gate.acquire(FakeFolderScanner::openGate);  // the listing does not finish
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->openFile(QStringLiteral("/photos/holiday/./hotel.jpg"));

    QCOMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), QStringLiteral("/photos/holiday/hotel.jpg"));
    QCOMPARE(m_navigator->currentIndex(), -1);
    QVERIFY(!m_navigator->canGoToNext());
}

void TestNavigator::findsPositionWhenFolderIsListed()
{
    openAndWaitForListing(QStringLiteral("/photos/holiday/hotel.jpg"));

    QCOMPARE(m_navigator->currentIndex(), 1);
    QCOMPARE(m_navigator->mediaCount(), 3);
    QVERIFY(m_navigator->canGoToPrevious());
    QVERIFY(m_navigator->canGoToNext());
}

void TestNavigator::goesToNextAndPrevious()
{
    openAndWaitForListing(QStringLiteral("/photos/holiday/hotel.jpg"));
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->goToNext();
    m_navigator->goToPrevious();
    m_navigator->goToPrevious();

    QCOMPARE(requestSpy.count(), 3);
    QCOMPARE(requestSpy.at(0).first().toString(), holidayImages.at(2));
    QCOMPARE(requestSpy.at(1).first().toString(), holidayImages.at(1));
    QCOMPARE(requestSpy.at(2).first().toString(), holidayImages.at(0));
    QCOMPARE(m_navigator->currentIndex(), 0);
}

void TestNavigator::stopsAtEnds()
{
    openAndWaitForListing(holidayImages.first());
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->goToPrevious();
    QVERIFY(!m_navigator->canGoToPrevious());
    m_navigator->goToNext();
    m_navigator->goToNext();
    m_navigator->goToNext();

    QCOMPARE(requestSpy.count(), 2);  // previous at the start and next at the end did nothing
    QCOMPARE(m_navigator->currentIndex(), 2);
    QVERIFY(!m_navigator->canGoToNext());
}

void TestNavigator::disablesNavigationForImageNotInListing()
{
    openAndWaitForListing(QStringLiteral("/photos/holiday/scan"));  // no extension, so not listed

    QCOMPARE(m_navigator->currentIndex(), -1);
    QCOMPARE(m_navigator->mediaCount(), 3);
    QVERIFY(!m_navigator->canGoToPrevious());
    QVERIFY(!m_navigator->canGoToNext());
}

void TestNavigator::doesNotListSameFolderAgain()
{
    openAndWaitForListing(holidayImages.first());

    m_navigator->openFile(holidayImages.last());

    QCOMPARE(m_navigator->currentIndex(), 2);
    QCOMPARE(m_folderScanner->listingCount.load(), 1);
}

void TestNavigator::ignoresListingOfPreviousFolder()
{
    m_folderScanner->gate.acquire(FakeFolderScanner::openGate);
    m_navigator->openFile(holidayImages.first());
    m_navigator->openFile(petImages.last());
    QSignalSpy positionSpy(m_navigator.get(), &Navigator::positionChanged);

    m_folderScanner->gate.release(2);  // both listings finish, in either order

    QTRY_COMPARE(m_folderScanner->listingCount.load(), 2);
    QTRY_COMPARE(m_navigator->mediaCount(), 2);
    QCOMPARE(m_navigator->currentIndex(), 1);
    QCOMPARE(positionSpy.count(), 1);
}

void TestNavigator::listsInChosenOrder()
{
    m_navigator->setSorting({SortOrder::Date});

    openAndWaitForListing(holidayImages.first());

    QCOMPARE(m_folderScanner->lastSortOrder.load(), SortOrder::Date);
    QCOMPARE(m_navigator->currentIndex(), 2);  // the fake reverses the folder for date order
}

void TestNavigator::changingOrderListsAgainAndKeepsImage()
{
    openAndWaitForListing(holidayImages.first());
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->setSorting({SortOrder::Date});
    waitForListing();

    QCOMPARE(m_folderScanner->listingCount.load(), 2);
    QCOMPARE(m_navigator->currentIndex(), 2);
    QCOMPARE(requestSpy.count(), 0);  // the image on screen stays
}

void TestNavigator::sameOrderDoesNotListAgain()
{
    openAndWaitForListing(holidayImages.first());

    m_navigator->setSorting({SortOrder::Name});

    QCOMPARE(m_navigator->currentIndex(), 0);
    QCOMPARE(m_folderScanner->listingCount.load(), 1);
}

void TestNavigator::wrapsAroundWhenEnabled()
{
    openAndWaitForListing(holidayImages.last());
    m_navigator->setWrapAround(true);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->goToNext();
    QCOMPARE(m_navigator->currentIndex(), 0);
    m_navigator->goToPrevious();

    QCOMPARE(m_navigator->currentIndex(), 2);
    QCOMPARE(requestSpy.count(), 2);
    QCOMPARE(requestSpy.at(0).first().toString(), holidayImages.first());
    QCOMPARE(requestSpy.at(1).first().toString(), holidayImages.last());
}

void TestNavigator::singleImageDoesNotWrapAround()
{
    m_navigator->setWrapAround(true);

    openAndWaitForListing(singleImage);

    QCOMPARE(m_navigator->currentIndex(), 0);
    QVERIFY(!m_navigator->canGoToNext());
    QVERIFY(!m_navigator->canGoToPrevious());
}

void TestNavigator::opensAFolderAtItsFirstImage()
{
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->openFolder(holidayFolder);

    QTRY_COMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), holidayImages.first());
    QCOMPARE(m_navigator->currentIndex(), 0);
    QCOMPARE(m_navigator->mediaCount(), 3);
    QVERIFY(m_navigator->canGoToNext());
}

void TestNavigator::opensAFolderInTheChosenOrder()
{
    m_navigator->setSorting({SortOrder::Date});
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->openFolder(holidayFolder);

    QTRY_COMPARE(requestSpy.count(), 1);
    QCOMPARE(requestSpy.first().first().toString(), holidayImages.last());  // the fake reverses for date order
}

void TestNavigator::reportsAFolderWithoutImages()
{
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);
    QSignalSpy emptySpy(m_navigator.get(), &Navigator::folderHasNoMedia);

    m_navigator->openFolder(emptyFolder);

    QTRY_COMPARE(emptySpy.count(), 1);
    QCOMPARE(emptySpy.first().first().toString(), emptyFolder);
    QCOMPARE(requestSpy.count(), 0);
    QCOMPARE(m_navigator->currentIndex(), -1);
}

void TestNavigator::anImageOpenedMeanwhileWinsOverTheFolder()
{
    m_folderScanner->gate.acquire(FakeFolderScanner::openGate);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);
    m_navigator->openFolder(holidayFolder);
    m_navigator->openFile(petImages.last());

    m_folderScanner->gate.release(2);  // both listings finish, in either order

    QTRY_COMPARE(m_folderScanner->listingCount.load(), 2);
    QTRY_COMPARE(m_navigator->mediaCount(), 2);
    QCOMPARE(m_navigator->currentIndex(), 1);
    QCOMPARE(requestSpy.count(), 1);  // only the image; the folder's first image is not shown
    QCOMPARE(requestSpy.first().first().toString(), petImages.last());
}

void TestNavigator::clearForgetsTheFolder()
{
    openAndWaitForListing(QStringLiteral("/photos/holiday/hotel.jpg"));
    QSignalSpy positionSpy(m_navigator.get(), &Navigator::positionChanged);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);

    m_navigator->clear();
    m_navigator->goToNext();

    QCOMPARE(positionSpy.count(), 1);
    QCOMPARE(requestSpy.count(), 0);
    QCOMPARE(m_navigator->currentIndex(), -1);
    QCOMPARE(m_navigator->mediaCount(), 0);
    QVERIFY(!m_navigator->canGoToPrevious());
    QVERIFY(!m_navigator->canGoToNext());
}

void TestNavigator::clearIgnoresAListingOnItsWay()
{
    m_folderScanner->gate.acquire(FakeFolderScanner::openGate);
    QSignalSpy requestSpy(m_navigator.get(), &Navigator::fileRequested);
    m_navigator->openFolder(holidayFolder);

    m_navigator->clear();
    m_folderScanner->gate.release(1);

    QTRY_COMPARE(m_folderScanner->listingCount.load(), 1);
    QTest::qWait(50);                 // give the listing time to arrive, if it were not ignored
    QCOMPARE(requestSpy.count(), 0);  // the folder's first image does not replace the server image
    QCOMPARE(m_navigator->mediaCount(), 0);
}

void TestNavigator::clearedSortingChangeListsNothing()
{
    openAndWaitForListing(holidayImages.first());
    m_navigator->clear();

    m_navigator->setSorting({SortOrder::Date});

    QTest::qWait(50);
    QCOMPARE(m_folderScanner->listingCount.load(), 1);
    QCOMPARE(m_navigator->mediaCount(), 0);
}

void TestNavigator::opensTheSameFolderAgainAfterClear()
{
    openAndWaitForListing(holidayImages.first());
    m_navigator->clear();

    openAndWaitForListing(holidayImages.last());

    QCOMPARE(m_folderScanner->listingCount.load(), 2);
    QCOMPARE(m_navigator->currentIndex(), 2);
    QVERIFY(m_navigator->canGoToPrevious());
}

void TestNavigator::openAndWaitForListing(const QString& filePath)
{
    QSignalSpy positionSpy(m_navigator.get(), &Navigator::positionChanged);
    m_navigator->openFile(filePath);
    QVERIFY(positionSpy.wait());
}

void TestNavigator::waitForListing()
{
    QSignalSpy positionSpy(m_navigator.get(), &Navigator::positionChanged);
    QVERIFY(positionSpy.wait());
}

}  // namespace photobook::viewer

QTEST_GUILESS_MAIN(photobook::viewer::TestNavigator)

#include "TestNavigator.moc"
