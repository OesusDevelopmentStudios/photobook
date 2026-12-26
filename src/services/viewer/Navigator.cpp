/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Navigator.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include <QDir>
#include <QFileInfo>
#include <QtConcurrentRun>

namespace
{

// Loading the next page starts this many items before the end of the loaded results, so stepping rarely
// has to wait for it.
constexpr int libraryRowsAhead = 10;

// Same form as the paths the folder scanner returns, so they can be compared.
QString normalizedPath(const QString& filePath)
{
    return QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
}

}  // namespace

namespace photobook::viewer
{

Navigator::Navigator(std::unique_ptr<local_media::FolderScanner> folderScanner,
                     local_media::WebMediaFetcher* webFetcher,
                     QObject* parent)
    : QObject(parent)
    , m_folderScanner(std::move(folderScanner))
    , m_webFetcher(webFetcher)
{
    connect(&m_listingWatcher, &QFutureWatcher<FolderListing>::finished, this, &Navigator::takeFolderListing);
}

Navigator::~Navigator() = default;

void Navigator::openFile(const QString& filePath)
{
    stopLoadingWebMedia();
    stopBrowsingLibrary();
    m_currentPath = normalizedPath(filePath);
    Q_EMIT fileRequested(m_currentPath);

    const QString folderPath = QFileInfo(m_currentPath).path();
    m_requestedFolderPath = folderPath;
    if (folderPath == m_folderPath)
    {
        m_currentIndex = m_mediaPaths.indexOf(m_currentPath);
    }
    else
    {
        clearListing();
        startListingFolder(folderPath);
    }

    Q_EMIT positionChanged();
}

void Navigator::openFolder(const QString& folderPath)
{
    stopLoadingWebMedia();
    stopBrowsingLibrary();
    m_currentPath.clear();  // the first item follows once the folder is listed
    clearListing();
    m_requestedFolderPath = normalizedPath(folderPath);
    startListingFolder(m_requestedFolderPath);
    Q_EMIT positionChanged();
}

void Navigator::clear()
{
    stopLoadingWebMedia();
    stopBrowsingLibrary();
    m_currentPath.clear();
    m_requestedFolderPath.clear();
    clearListing();
    Q_EMIT positionChanged();
}

int Navigator::openDropped(const QList<QUrl>& urls)
{
    int unreadable = 0;
    std::optional<QFileInfo> first;
    std::optional<QUrl> firstWebAddress;
    for (const QUrl& url : urls)
    {
        const QFileInfo item(url.toLocalFile());
        const bool webAddress = url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https");
        if (webAddress && m_webFetcher != nullptr)
        {
            firstWebAddress = firstWebAddress.value_or(url);
        }
        else if (!url.isLocalFile() || !item.exists())
        {
            ++unreadable;
        }
        else if (!first.has_value())
        {
            first = item;
        }
    }

    if (first.has_value())
    {
        first->isDir() ? openFolder(first->filePath()) : openFile(first->filePath());
    }
    else if (firstWebAddress.has_value())
    {
        fetchWebMedia(*firstWebAddress);
    }

    return unreadable;
}

void Navigator::stopLoadingWebMedia()
{
    if (m_webFetch.has_value())
    {
        m_webFetch->request_stop();
        m_webFetch.reset();
    }
}

void Navigator::fetchWebMedia(const QUrl& url)
{
    stopLoadingWebMedia();
    stopBrowsingLibrary();
    m_currentPath.clear();
    m_requestedFolderPath.clear();  // a folder listing still on its way is ignored
    clearListing();
    const QString name = url.fileName().isEmpty() ? url.host() : url.fileName();
    Q_EMIT webMediaLoading(name);
    Q_EMIT positionChanged();

    m_webFetch.emplace();
    const std::stop_token stopToken = m_webFetch->get_token();
    m_webFetcher->fetch(url, stopToken).then(this, [this, name, stopToken](const local_media::WebFetchResult& fetched) {
        if (stopToken.stop_requested())
        {
            return;  // something else was opened meanwhile
        }

        m_webFetch.reset();
        if (fetched.has_value())
        {
            openAlone(*fetched);
        }
        else
        {
            Q_EMIT webMediaFailed(name, local_media::describe(fetched.error()));
        }
    });
}

// Not its folder's: the fetcher's folder holds everything dropped since the start.
void Navigator::openAlone(const QString& filePath)
{
    m_currentPath = normalizedPath(filePath);
    m_folderPath = QFileInfo(m_currentPath).path();
    m_mediaPaths = {m_currentPath};
    m_currentIndex = 0;
    Q_EMIT fileRequested(m_currentPath);
    Q_EMIT positionChanged();
}

void Navigator::openLibraryMedia(library::Library* library, int row)
{
    stopLoadingWebMedia();
    stopBrowsingLibrary();
    m_currentPath.clear();
    m_requestedFolderPath.clear();  // a folder listing still on its way is ignored
    clearListing();

    m_library = library;
    connect(m_library, &library::Library::rowsInserted, this, [this](const QModelIndex&, int first, int last) {
        takeLibraryRows(first, last);
    });
    connect(m_library, &library::Library::modelReset, this, [this]() {
        stopBrowsingLibrary();
        Q_EMIT positionChanged();
    });
    connect(m_library, &library::Library::totalCountChanged, this, &Navigator::positionChanged);
    connect(m_library, &library::Library::allLoadedChanged, this, &Navigator::positionChanged);
    connect(m_library, &library::Library::rowsRemoved, this, [this](const QModelIndex&, int first, int last) {
        followRemovedLibraryRows(first, last);
    });
    goToLibraryRow(row);
}

void Navigator::continueFrom(int mediaId)
{
    const int row = isBrowsingLibrary() ? m_library->rowOf(mediaId) : -1;
    m_rowIsOnScreen = row >= 0;
    if (row >= 0 && row != m_currentIndex)
    {
        m_waitingForRow = -1;
        m_currentIndex = row;
        Q_EMIT positionChanged();
    }
}

void Navigator::returnToRow()
{
    if (!isBrowsingLibrary() || m_rowIsOnScreen)
    {
        return;
    }

    if (loadedLibraryRows() == 0)
    {
        Q_EMIT nothingLeftToShow();
        return;
    }

    goToLibraryRow(std::clamp(m_currentIndex, 0, loadedLibraryRows() - 1));
}

void Navigator::setSorting(const local_media::Sorting& sorting)
{
    if (sorting == m_sorting)
    {
        return;
    }

    m_sorting = sorting;
    if (m_requestedFolderPath.isEmpty())
    {
        return;
    }

    const QStringList removed = m_removedWhileListing;  // still gone in the new order
    clearListing();
    m_removedWhileListing = removed;
    startListingFolder(m_requestedFolderPath);
    Q_EMIT positionChanged();
}

void Navigator::setWrapAround(bool wrapAround)
{
    if (wrapAround != m_wrapAround)
    {
        m_wrapAround = wrapAround;
        Q_EMIT positionChanged();
    }
}

void Navigator::goToPrevious()
{
    if (!canGoToPrevious())
    {
        return;
    }

    if (isBrowsingLibrary())
    {
        goToLibraryRow(m_currentIndex > 0 ? m_currentIndex - 1 : loadedLibraryRows() - 1);
        return;
    }

    goToIndex((m_currentIndex + mediaCount() - 1) % mediaCount());
}

void Navigator::goToNext()
{
    if (!canGoToNext())
    {
        return;
    }

    if (isBrowsingLibrary())
    {
        goToNextLibraryRow();
        return;
    }

    goToIndex((m_currentIndex + 1) % mediaCount());
}

int Navigator::currentIndex() const
{
    return m_currentIndex;
}

int Navigator::mediaCount() const
{
    return isBrowsingLibrary() ? m_library->totalCount() : static_cast<int>(m_mediaPaths.size());
}

bool Navigator::canGoToPrevious() const
{
    if (isBrowsingLibrary())
    {
        const bool allLoaded = !m_library->hasMoreToLoad();
        return m_currentIndex > 0 || (m_wrapAround && allLoaded && loadedLibraryRows() > 1);
    }

    if (m_currentIndex < 0 || mediaCount() < 2)
    {
        return false;
    }

    return m_wrapAround || m_currentIndex > 0;
}

bool Navigator::canGoToNext() const
{
    if (isBrowsingLibrary())
    {
        const bool moreAfter = m_currentIndex + 1 < loadedLibraryRows() || m_library->hasMoreToLoad();
        return moreAfter || (m_wrapAround && loadedLibraryRows() > 1);
    }

    if (m_currentIndex < 0 || mediaCount() < 2)
    {
        return false;
    }

    return m_wrapAround || m_currentIndex < mediaCount() - 1;
}

bool Navigator::isBrowsingLibrary() const
{
    return m_library != nullptr;
}

void Navigator::startListingFolder(const QString& folderPath)
{
    m_listingWatcher.setFuture(QtConcurrent::run([folderScanner = m_folderScanner, folderPath, sorting = m_sorting]() {
        return FolderListing{folderPath, sorting, folderScanner->listMedia(folderPath, sorting)};
    }));
}

void Navigator::clearListing()
{
    m_folderPath.clear();
    m_mediaPaths.clear();
    m_removedWhileListing.clear();
    m_currentIndex = -1;
}

void Navigator::takeFolderListing()
{
    FolderListing listing = m_listingWatcher.result();

    // In the meantime another folder may have been opened, or the sorting changed.
    if (listing.folderPath != m_requestedFolderPath || listing.sorting != m_sorting)
    {
        return;
    }

    m_folderPath = listing.folderPath;
    m_mediaPaths = std::move(listing.mediaPaths);
    const QStringList removed = std::exchange(m_removedWhileListing, {});
    if (!m_currentPath.isEmpty())
    {
        m_currentIndex = m_mediaPaths.indexOf(m_currentPath);
        Q_EMIT positionChanged();
        for (const QString& filePath : removed)
        {
            removeFile(filePath);
        }

        return;
    }

    // A folder was opened: show its first item.
    m_mediaPaths.removeIf([&removed](const QString& filePath) { return removed.contains(filePath); });
    if (m_mediaPaths.isEmpty())
    {
        Q_EMIT positionChanged();
        Q_EMIT folderHasNoMedia(m_folderPath);
        return;
    }

    goToIndex(0);
}

void Navigator::goToIndex(int index)
{
    m_currentIndex = index;
    m_currentPath = m_mediaPaths.at(index);
    Q_EMIT fileRequested(m_currentPath);
    Q_EMIT positionChanged();
}

// Leaves the position as it is; the caller sets the new one.
void Navigator::stopBrowsingLibrary()
{
    if (m_library != nullptr)
    {
        disconnect(m_library, nullptr, this, nullptr);
        m_library = nullptr;
        m_currentIndex = -1;
    }

    m_waitingForRow = -1;
}

void Navigator::goToLibraryRow(int row)
{
    m_waitingForRow = -1;
    m_rowIsOnScreen = true;
    m_currentIndex = row;
    Q_EMIT libraryMediaRequested(row);
    Q_EMIT positionChanged();
    loadMoreIfNearTheEnd();
}

void Navigator::goToNextLibraryRow()
{
    const int nextRow = m_currentIndex + 1;
    if (nextRow < loadedLibraryRows())
    {
        goToLibraryRow(nextRow);
    }
    else if (m_library->hasMoreToLoad())
    {
        m_waitingForRow = nextRow;  // takeLibraryRows() shows it
        m_library->loadMore();
    }
    else
    {
        goToLibraryRow(0);  // wrap-around, which canGoToNext() allowed
    }
}

// As followRemovedLibraryRows() does for library rows
void Navigator::removeFile(const QString& filePath)
{
    if (isBrowsingLibrary())
    {
        return;
    }

    if (m_folderPath.isEmpty())  // not listed yet
    {
        m_removedWhileListing.append(filePath);
        return;
    }

    const qsizetype index = m_mediaPaths.indexOf(filePath);
    const bool shown = filePath == m_currentPath;
    if (index >= 0)
    {
        m_mediaPaths.removeAt(index);
        if (!shown && m_currentIndex > index)
        {
            --m_currentIndex;
        }
    }

    if (!shown)
    {
        Q_EMIT positionChanged();
        return;
    }

    if (m_mediaPaths.isEmpty())
    {
        m_currentPath.clear();
        m_currentIndex = -1;
        Q_EMIT positionChanged();
        Q_EMIT nothingLeftToShow();
        return;
    }

    // Not in the listing, made after it went: the first one, as when a folder is opened
    const qsizetype next = index < 0 ? 0 : std::min(index, m_mediaPaths.size() - 1);
    goToIndex(static_cast<int>(next));
}

// The next item takes the place of a removed one; at the end, the previous one does.
void Navigator::followRemovedLibraryRows(int first, int last)
{
    if (m_currentIndex < first)
    {
        Q_EMIT positionChanged();
        return;
    }

    if (m_currentIndex > last)
    {
        m_currentIndex -= last - first + 1;
        Q_EMIT positionChanged();
        return;
    }

    if (!m_rowIsOnScreen)
    {
        m_currentIndex = first - 1;  // the next one is what took the row's place
        Q_EMIT positionChanged();
        return;
    }

    if (first < loadedLibraryRows())
    {
        goToLibraryRow(first);
    }
    else if (m_library->hasMoreToLoad())
    {
        m_currentIndex = first;
        m_waitingForRow = first;  // takeLibraryRows() shows it
        m_library->loadMore();
    }
    else if (loadedLibraryRows() > 0)
    {
        goToLibraryRow(loadedLibraryRows() - 1);
    }
    else
    {
        Q_EMIT nothingLeftToShow();
    }
}

void Navigator::takeLibraryRows(int first, int last)
{
    if (first <= m_currentIndex)  // before the item shown, e.g. a variant unlinked from an earlier one
    {
        m_currentIndex += last - first + 1;
    }

    if (m_waitingForRow >= 0 && m_waitingForRow < loadedLibraryRows())
    {
        goToLibraryRow(m_waitingForRow);
        return;
    }

    Q_EMIT positionChanged();  // e.g. the last loaded item has a next one now
    loadMoreIfNearTheEnd();
}

void Navigator::loadMoreIfNearTheEnd()
{
    if (m_currentIndex + libraryRowsAhead >= loadedLibraryRows())
    {
        m_library->loadMore();  // does nothing if all is loaded or a page is already on its way
    }
}

int Navigator::loadedLibraryRows() const
{
    return m_library->count();
}

}  // namespace photobook::viewer
