/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>
#include <optional>
#include <stop_token>

#include <QFutureWatcher>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrl>

#include "FolderScanner.hpp"
#include "Library.hpp"
#include "WebMediaFetcher.hpp"

namespace photobook::viewer
{

// The neighbours are a local folder's media, or the library's results. A folder is listed in the background:
// until then, next and previous are not available. It is in name order, without wrap-around, unless set
// otherwise (e.g. by a slideshow). Library media keep the library's order; pages load ahead near the end of
// the loaded results, and wrapping from the first to the last needs all of them loaded.
class Navigator : public QObject
{
    Q_OBJECT

    struct FolderListing
    {
        QString folderPath;
        local_media::Sorting sorting;
        QStringList mediaPaths;
    };

    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY positionChanged)
    Q_PROPERTY(int mediaCount READ mediaCount NOTIFY positionChanged)
    Q_PROPERTY(bool canGoToPrevious READ canGoToPrevious NOTIFY positionChanged)
    Q_PROPERTY(bool canGoToNext READ canGoToNext NOTIFY positionChanged)
    Q_PROPERTY(bool browsingLibrary READ isBrowsingLibrary NOTIFY positionChanged)

public:
    // webFetcher: for dropped web addresses; none, and they cannot be read
    explicit Navigator(std::unique_ptr<local_media::FolderScanner> folderScanner,
                       local_media::WebMediaFetcher* webFetcher = nullptr,
                       QObject* parent = nullptr);
    ~Navigator() override;

    void openFile(const QString& filePath);
    // Its first item in the current order, once listed
    void openFolder(const QString& folderPath);
    // The first dropped item that can be read: a folder as openFolder(), a file as openFile() (the others of the drop
    // are its folder's anyway, or not shown). With no such item, the first web address (http or https) is fetched and
    // shown alone, nothing to step to: webMediaLoading() meanwhile, then the file, or webMediaFailed(). Opening
    // anything else stops it, as does stopLoadingWebMedia(). Gives how many items could be neither: paths that do not
    // exist here (e.g. a file in another sandboxed app's own document folder), other addresses.
    int openDropped(const QList<QUrl>& urls);
    void stopLoadingWebMedia();
    // Previous and next do nothing until a file or folder is opened again; a listing on its way is ignored.
    void clear();
    // Its results changing, e.g. by a new search, ends the browsing; the item on screen stays.
    void openLibraryMedia(library::Library* library, int row);
    // The library item on screen, which may have been shown without a step, e.g. another variant. In the list, next and
    // previous go on from it; else from the row stepped to, and the item stays when that row goes.
    void continueFrom(int mediaId);
    // Shows the row again if the item on screen is another one, e.g. a deleted variant
    void returnToRow();
    void setSorting(const local_media::Sorting& sorting);  // lists the folder again if it changed
    void setWrapAround(bool wrapAround);
    Q_INVOKABLE void goToPrevious();
    Q_INVOKABLE void goToNext();
    // A file of the folder that is gone, e.g. moved to the trash: the next one takes its place if it was shown. While
    // the folder is being listed, that happens once the listing is in.
    void removeFile(const QString& filePath);

    int currentIndex() const;  // -1 while the folder is being listed, or if the item is not in the list
    int mediaCount() const;    // in the library, the total of its results; -1 until the server has counted
    bool canGoToPrevious() const;
    bool canGoToNext() const;
    bool isBrowsingLibrary() const;

Q_SIGNALS:
    void fileRequested(const QString& filePath);
    void libraryMediaRequested(int row);
    void positionChanged();
    void folderHasNoMedia(const QString& folderPath);
    // The item shown was removed (a library item deleted, a file moved to the trash) and no other is left to show
    void nothingLeftToShow();
    void webMediaLoading(const QString& fileName);  // a name for it, from the address
    void webMediaFailed(const QString& fileName, const QString& message);

private:
    void startListingFolder(const QString& folderPath);
    void fetchWebMedia(const QUrl& url);
    void openAlone(const QString& filePath);
    void clearListing();
    void takeFolderListing();
    void goToIndex(int index);

    void stopBrowsingLibrary();
    void goToLibraryRow(int row);
    void goToNextLibraryRow();
    void takeLibraryRows(int first, int last);
    void followRemovedLibraryRows(int first, int last);
    void loadMoreIfNearTheEnd();
    int loadedLibraryRows() const;

    // Shared with the background listing, which can outlive this object.
    std::shared_ptr<const local_media::FolderScanner> m_folderScanner;
    QFutureWatcher<FolderListing> m_listingWatcher;

    local_media::Sorting m_sorting;
    bool m_wrapAround = false;

    QString m_currentPath;
    QString m_requestedFolderPath;  // the folder being shown, whose listing is wanted
    QString m_folderPath;           // the folder m_mediaPaths belongs to
    QStringList m_mediaPaths;
    QStringList m_removedWhileListing;  // left out of the listing, which may have been made before they went
    int m_currentIndex = -1;            // in the folder, or the row in the library

    QPointer<library::Library> m_library;  // set while browsing the library
    bool m_rowIsOnScreen = true;           // else an item that is not in the library's list, see continueFrom()
    int m_waitingForRow = -1;              // stepped past the loaded results; shown once its page is in

    local_media::WebMediaFetcher* m_webFetcher;
    std::optional<std::stop_source> m_webFetch;  // while one loads
};

}  // namespace photobook::viewer
