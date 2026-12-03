/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include <QFutureWatcher>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrl>

#include "FolderScanner.hpp"
#include "Library.hpp"

namespace photobook::viewer
{

// The neighbours are a local folder's images, or the library's results. A folder is listed in the background:
// until then, next and previous are not available. It is in name order, without wrap-around, unless set
// otherwise (e.g. by a slideshow). Library images keep the library's order; pages load ahead near the end of
// the loaded results, and wrapping from the first to the last needs all of them loaded.
class Navigator : public QObject
{
    Q_OBJECT

    struct FolderListing
    {
        QString folderPath;
        local_media::Sorting sorting;
        QStringList imagePaths;
    };

    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY positionChanged)
    Q_PROPERTY(int mediaCount READ mediaCount NOTIFY positionChanged)
    Q_PROPERTY(bool canGoToPrevious READ canGoToPrevious NOTIFY positionChanged)
    Q_PROPERTY(bool canGoToNext READ canGoToNext NOTIFY positionChanged)
    Q_PROPERTY(bool browsingLibrary READ isBrowsingLibrary NOTIFY positionChanged)

public:
    explicit Navigator(std::unique_ptr<local_media::FolderScanner> folderScanner, QObject* parent = nullptr);
    ~Navigator() override;

    void openFile(const QString& filePath);
    // Its first image in the current order, once listed
    void openFolder(const QString& folderPath);
    // The first dropped item that can be read: a folder as openFolder(), a file as openFile() (the others of the drop
    // are its folder's anyway, or not shown). Gives how many could not be read: web addresses and paths that do not
    // exist here, e.g. a file in another sandboxed app's own document folder.
    int openDropped(const QList<QUrl>& urls);
    // Previous and next do nothing until an image or folder is opened again; a listing on its way is ignored.
    void clear();
    // Its results changing, e.g. by a new search, ends the browsing; the image on screen stays.
    void openLibraryMedia(library::Library* library, int row);
    void setSorting(const local_media::Sorting& sorting);  // lists the folder again if it changed
    void setWrapAround(bool wrapAround);
    Q_INVOKABLE void goToPrevious();
    Q_INVOKABLE void goToNext();
    // A file of the folder that is gone, e.g. moved to the trash: the next one takes its place if it was shown
    void removeFile(const QString& filePath);

    int currentIndex() const;  // -1 while the folder is being listed, or if the image is not in the list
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

private:
    void startListingFolder(const QString& folderPath);
    void clearListing();
    void takeFolderListing();
    void goToIndex(int index);

    void stopBrowsingLibrary();
    void goToLibraryRow(int row);
    void goToNextLibraryRow();
    void takeLibraryRows();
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
    QString m_folderPath;           // the folder m_imagePaths belongs to
    QStringList m_imagePaths;
    int m_currentIndex = -1;  // in the folder, or the row in the library

    QPointer<library::Library> m_library;  // set while browsing the library
    int m_waitingForRow = -1;              // stepped past the loaded results; shown once its page is in
};

}  // namespace photobook::viewer
