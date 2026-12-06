/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Library.hpp"

#include <algorithm>
#include <limits>
#include <utility>

#include <KLocalizedString>
#include <QRandomGenerator>

#include "ErrorMessages.hpp"
#include "utils/Duration.hpp"

namespace
{

using namespace photobook::server_client;

}  // namespace

namespace photobook::library
{

Library::Library(connection::Connection* connection, Content content, QObject* parent)
    : QAbstractListModel(parent)
    , m_connection(connection)
    , m_content(content)
{
    connect(m_connection, &connection::Connection::stateChanged, this, &Library::reload);
    reload();
}

void Library::search(const QString& text)
{
    const QString searchText = text.trimmed();
    const bool changed = searchText != m_searchText;
    m_searchText = searchText;
    reload();
    if (changed)
    {
        Q_EMIT searchChanged();
    }
}

void Library::openAlbum(const QString& albumName)
{
    Q_ASSERT(m_content == Content::Album);
    m_albumName = albumName;
    Q_EMIT searchChanged();  // the album is its search
    reload();
}

QString Library::albumName() const
{
    return m_albumName;
}

void Library::reload()
{
    ++m_searchNumber;
    clearMedia();
    setTotalCount(-1);
    setErrorMessage({});
    setLoading(false);
    if (!isLoggedIn())
    {
        setSelecting(false);
        return;
    }

    if (m_content == Content::Album && m_albumName.isEmpty())
    {
        return;
    }

    m_complete = false;
    if (m_order == Order::Random)
    {
        m_randomSeed = QRandomGenerator::global()->bounded(Q_INT64_C(1), std::numeric_limits<qint64>::max());
    }

    loadPage({});
}

void Library::loadMore()
{
    fetchMore({});
}

QString Library::searchText() const
{
    return m_searchText;
}

Library::Order Library::order() const
{
    return m_order;
}

void Library::setOrder(Order order)
{
    if (order != m_order || order == Order::Random)  // choosing random again shuffles again
    {
        m_order = order;
        reload();  // before the announcement, as in search()
        Q_EMIT searchChanged();
    }
}

bool Library::isLoading() const
{
    return m_loading;
}

QString Library::errorMessage() const
{
    return m_errorMessage;
}

QString Library::effectiveQuery() const
{
    return m_effectiveQuery;
}

int Library::count() const
{
    return static_cast<int>(m_images.size());
}

std::optional<server_client::Media> Library::mediaAt(int row) const
{
    if (row < 0 || row >= count())
    {
        return std::nullopt;
    }

    return m_images.at(row);
}

int Library::totalCount() const
{
    return m_totalCount;
}

bool Library::hasMoreToLoad() const
{
    return !m_complete;
}

void Library::replaceMedia(const server_client::Media& image)
{
    const auto found = std::ranges::find(m_images, image.id, &server_client::Media::id);
    if (found == m_images.end())
    {
        return;
    }

    *found = image;
    const QModelIndex changed = index(static_cast<int>(std::distance(m_images.begin(), found)));
    Q_EMIT dataChanged(changed, changed);
}

void Library::startSelecting()
{
    setSelecting(true);
}

void Library::stopSelecting()
{
    clearSelection();
    setSelecting(false);
}

bool Library::isSelecting() const
{
    return m_selecting;
}

void Library::toggleSelected(int row)
{
    const std::optional<server_client::Media> image = mediaAt(row);
    if (!image.has_value())
    {
        return;
    }

    QSet<int> selection = m_selectedImageIds;
    if (!selection.remove(image->id))
    {
        selection.insert(image->id);
    }

    m_rangeStartRow = row;
    setSelecting(true);
    setSelection(selection);
}

void Library::selectRange(int row, bool addToSelection)
{
    if (row < 0 || row >= count())
    {
        return;
    }

    const int start = m_rangeStartRow >= 0 ? m_rangeStartRow : row;  // no start yet: this image alone
    QSet<int> selection = addToSelection ? m_selectedImageIds : QSet<int>();
    for (int rangeRow = std::min(start, row); rangeRow <= std::max(start, row); ++rangeRow)
    {
        selection.insert(m_images.at(rangeRow).id);
    }

    m_rangeStartRow = start;
    setSelecting(true);
    setSelection(selection);
}

void Library::clearSelection()
{
    m_rangeStartRow = -1;
    setSelection({});
}

QList<server_client::Media> Library::chosenMedia(int row) const
{
    if (!m_selectedImageIds.isEmpty())
    {
        return selectedImages();
    }

    const std::optional<server_client::Media> media = mediaAt(row);
    return media.has_value() ? QList<server_client::Media>{*media} : QList<server_client::Media>{};
}

int Library::chosenVideoCount(int row) const
{
    const QList<server_client::Media> chosen = chosenMedia(row);
    return int(std::ranges::count(chosen, server_client::MediaKind::Video, &server_client::Media::mediaKind));
}

int Library::mediaIdAt(int row) const
{
    const std::optional<server_client::Media> media = mediaAt(row);
    return media.has_value() ? media->id : -1;
}

bool Library::isSelectedAt(int row) const
{
    const std::optional<server_client::Media> media = mediaAt(row);
    return media.has_value() && m_selectedImageIds.contains(media->id);
}

int Library::chosenCount(int row) const
{
    return static_cast<int>(chosenMedia(row).size());
}

void Library::deleteChosenMedia(int row)
{
    deleteMedia(chosenMedia(row));
}

void Library::deleteMediaAt(int row)
{
    if (const std::optional<server_client::Media> media = mediaAt(row))
    {
        deleteMedia({*media});
    }
}

int Library::selectedCount() const
{
    return static_cast<int>(m_selectedImageIds.size());
}

bool Library::isDeleting() const
{
    return m_deleting;
}

void Library::deleteMedia(const QList<server_client::Media>& media)
{
    server_client::ServerClient* client = m_connection->client();
    if (m_deleting || media.isEmpty() || client == nullptr)
    {
        return;
    }

    QList<int> mediaIds;
    for (const server_client::Media& item : media)
    {
        mediaIds.append(item.id);
    }

    setDeleting(true);
    QFuture<server_client::Result<void>> answer =
        mediaIds.size() == 1 ? client->deleteMedia(mediaIds.first())
                             : client->deleteManyMedia(mediaIds).then([](const server_client::Result<int>& deleted) {
                                   return deleted.has_value()
                                              ? server_client::Result<void>()
                                              : server_client::Result<void>(std::unexpected(deleted.error()));
                               });
    answer.then(this, [this, mediaIds](const server_client::Result<void>& deleted) {
        setDeleting(false);
        if (!deleted.has_value())
        {
            Q_EMIT deleteFailed(i18nc(
                "@info %1 is the reason", "Nothing was deleted: %1", server_client::describeError(deleted.error())));
            return;
        }

        removeMedia(mediaIds);
        Q_EMIT mediaDeleted(mediaIds);
    });
}

void Library::setDeleting(bool deleting)
{
    if (deleting != m_deleting)
    {
        m_deleting = deleting;
        Q_EMIT deletingChanged();
    }
}

void Library::removeMedia(const QList<int>& mediaIds)
{
    const QSet<int> gone(mediaIds.begin(), mediaIds.end());
    QList<int> rows;
    for (int row = 0; row < count(); ++row)
    {
        if (gone.contains(m_images.at(row).id))
        {
            rows.append(row);
        }
    }

    if (rows.isEmpty())
    {
        return;
    }

    // Everything else first: whoever hears of a removed row finds the rest as it will be.
    const bool hadSelected = m_selectedImageIds.intersects(gone);
    m_selectedImageIds -= gone;
    m_rangeStartRow = -1;
    const bool countKnown = m_totalCount >= 0;
    if (countKnown)
    {
        m_totalCount = std::max(0, m_totalCount - static_cast<int>(rows.size()));
    }

    for (auto row = rows.crbegin(); row != rows.crend(); ++row)
    {
        beginRemoveRows({}, *row, *row);
        m_images.removeAt(*row);
        endRemoveRows();
    }

    Q_EMIT countChanged();
    if (countKnown)
    {
        Q_EMIT totalCountChanged();
    }

    if (hadSelected)
    {
        Q_EMIT selectionChanged();
    }
}

bool Library::startMove(int row)
{
    // A selected item takes the selection along, any other moves alone.
    const std::optional<server_client::Media> dragged = mediaAt(row);
    if (m_content != Content::Album || m_changingAlbum || m_movingMediaId >= 0 || !dragged.has_value() || !isLoggedIn())
    {
        return false;
    }

    m_moveStart = m_images;
    m_moving = m_selectedImageIds.contains(dragged->id) ? selectedImages() : QList{*dragged};
    m_movingMediaId = dragged->id;
    m_rangeStartRow = -1;
    for (const server_client::Media& media : std::as_const(m_moving))
    {
        const int other = media.id == m_movingMediaId ? -1 : rowOf(media.id);
        if (other >= 0)
        {
            beginRemoveRows({}, other, other);
            m_images.removeAt(other);
            endRemoveRows();
        }
    }

    if (m_moving.size() > 1)
    {
        Q_EMIT countChanged();
    }

    Q_EMIT movingChanged();
    return true;
}

void Library::previewMove(int toRow)
{
    const int from = m_movingMediaId >= 0 ? rowOf(m_movingMediaId) : -1;
    if (from >= 0)
    {
        moveRowTo(from, std::clamp(toRow, 0, count() - 1));
    }
}

void Library::finishMove()
{
    const int place = m_movingMediaId >= 0 ? rowOf(m_movingMediaId) : -1;
    const QList<server_client::Media> previous = std::exchange(m_moveStart, {});
    const QList<server_client::Media> moving = std::exchange(m_moving, {});
    const int draggedId = std::exchange(m_movingMediaId, -1);
    if (place < 0)
    {
        if (draggedId >= 0)
        {
            Q_EMIT movingChanged();
        }

        return;
    }

    // They go just before the item after the place: the server knows no rows.
    const std::optional<int> beforeMediaId =
        place + 1 < count() ? std::optional(m_images.at(place + 1).id) : std::nullopt;
    const qsizetype countBefore = count();
    const auto dragged = std::ranges::find(moving, draggedId, &server_client::Media::id);
    insertRows(place + 1, QList(std::next(dragged), moving.end()));
    insertRows(place, QList(moving.begin(), dragged));
    if (!beforeMediaId.has_value() && !m_complete)
    {
        // The album's end is not loaded yet: they show again with its last page.
        const int first = rowOf(moving.first().id);
        beginRemoveRows({}, first, first + static_cast<int>(moving.size()) - 1);
        m_images.remove(first, moving.size());
        endRemoveRows();
    }

    if (count() != countBefore)
    {
        Q_EMIT countChanged();
    }

    Q_EMIT movingChanged();

    if (std::ranges::equal(m_images, previous, {}, &server_client::Media::id, &server_client::Media::id))
    {
        return;  // dropped where they were
    }

    QList<int> mediaIds;
    for (const server_client::Media& media : moving)
    {
        mediaIds.append(media.id);
    }

    setChangingAlbum(true);
    m_connection->client()
        ->moveInAlbum(m_albumName, mediaIds, beforeMediaId)
        .then(this, [this, previous, searchNumber = m_searchNumber](const server_client::Result<void>& moved) {
            setChangingAlbum(false);
            if (!moved.has_value())
            {
                if (searchNumber == m_searchNumber)  // else the list shows something else by now
                {
                    restoreOrder(previous);
                }

                Q_EMIT albumChangeFailed(i18nc("@info %1 is the reason",
                                               "The album's order did not change: %1",
                                               server_client::describeError(moved.error())));
            }
        });
}

// Row by row, so the grid can show them sliding back; pages that came meanwhile stay after them.
void Library::cancelMove()
{
    if (m_movingMediaId < 0)
    {
        return;
    }

    const QList<server_client::Media> previous = std::exchange(m_moveStart, {});
    m_moving.clear();
    m_movingMediaId = -1;
    const qsizetype countBefore = count();
    for (int row = 0; row < previous.size(); ++row)
    {
        const int now = rowOf(previous.at(row).id);
        if (now < 0)
        {
            insertRows(row, {previous.at(row)});
        }
        else
        {
            moveRowTo(now, row);
        }
    }

    if (count() != countBefore)
    {
        Q_EMIT countChanged();
    }

    Q_EMIT movingChanged();
}

int Library::movingMediaId() const
{
    return m_movingMediaId;
}

int Library::movingCount() const
{
    return static_cast<int>(m_moving.size());
}

QList<QUrl> Library::movingThumbnailUrls(int most) const
{
    QList<QUrl> urls;
    if (!isLoggedIn())
    {
        return urls;
    }

    QList<server_client::Media> moving = m_moving;
    const auto dragged = std::ranges::find(moving, m_movingMediaId, &server_client::Media::id);
    if (dragged != moving.end())
    {
        std::rotate(moving.begin(), dragged, std::next(dragged));
    }

    for (const server_client::Media& media : std::as_const(moving).first(std::min(most, movingCount())))
    {
        urls.append(m_connection->client()->thumbnailUrl(media.thumbnailLink, server_client::ThumbnailSize::Small));
    }

    return urls;
}

void Library::removeChosenFromAlbum(int row)
{
    server_client::ServerClient* client = m_connection->client();
    const QList<server_client::Media> chosen = chosenMedia(row);
    if (m_content != Content::Album || m_changingAlbum || chosen.isEmpty() || client == nullptr)
    {
        return;
    }

    QList<int> mediaIds;
    for (const server_client::Media& media : chosen)
    {
        mediaIds.append(media.id);
    }

    setChangingAlbum(true);
    const server_client::TagChanges changes{{}, {QStringLiteral("album:") + m_albumName}};
    client->changeTagsOfMedia(mediaIds, changes)
        .then(this, [this, mediaIds](const server_client::Result<QList<server_client::Media>>& changed) {
            setChangingAlbum(false);
            if (!changed.has_value())
            {
                Q_EMIT albumChangeFailed(i18nc("@info %1 is the reason",
                                               "Nothing left the album: %1",
                                               server_client::describeError(changed.error())));
                return;
            }

            removeMedia(mediaIds);
            Q_EMIT removedFromAlbum(*changed);
        });
}

// A last page always has media (the server gives a cursor only when more follow), so countChanged() tells of it.
bool Library::allLoaded() const
{
    return m_complete;
}

int Library::photoCount() const
{
    return static_cast<int>(
        std::ranges::count(m_images, server_client::MediaKind::Image, &server_client::Media::mediaKind));
}

int Library::videoCount() const
{
    return count() - photoCount();
}

QDateTime Library::firstTakenAt() const
{
    const auto first = std::ranges::min_element(m_images, {}, &server_client::Media::takenAt);
    return first == m_images.end() ? QDateTime() : first->takenAt;
}

QDateTime Library::lastTakenAt() const
{
    const auto last = std::ranges::max_element(m_images, {}, &server_client::Media::takenAt);
    return last == m_images.end() ? QDateTime() : last->takenAt;
}

bool Library::isChangingAlbum() const
{
    return m_changingAlbum;
}

void Library::setChangingAlbum(bool changing)
{
    if (changing != m_changingAlbum)
    {
        m_changingAlbum = changing;
        Q_EMIT changingAlbumChanged();
    }
}

int Library::rowOf(int mediaId) const
{
    const auto found = std::ranges::find(m_images, mediaId, &server_client::Media::id);
    return found == m_images.end() ? -1 : static_cast<int>(std::distance(m_images.begin(), found));
}

void Library::moveRowTo(int from, int to)
{
    if (from != to)
    {
        beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
        m_images.move(from, to);
        endMoveRows();
    }
}

void Library::insertRows(int row, const QList<server_client::Media>& media)
{
    if (!media.isEmpty())
    {
        beginInsertRows({}, row, row + static_cast<int>(media.size()) - 1);
        for (int offset = 0; offset < media.size(); ++offset)
        {
            m_images.insert(row + offset, media.at(offset));
        }

        endInsertRows();
    }
}

void Library::stopMoving()
{
    if (m_movingMediaId >= 0)
    {
        m_moveStart.clear();
        m_moving.clear();
        m_movingMediaId = -1;
        Q_EMIT movingChanged();
    }
}

// After a refused move; a page that came meanwhile stays after them.
void Library::restoreOrder(const QList<server_client::Media>& media)
{
    QSet<int> known;
    for (const server_client::Media& item : media)
    {
        known.insert(item.id);
    }

    QList<server_client::Media> restored = media;
    for (const server_client::Media& item : std::as_const(m_images))
    {
        if (!known.contains(item.id))
        {
            restored.append(item);
        }
    }

    beginResetModel();
    m_images = restored;
    endResetModel();
    Q_EMIT countChanged();
}

QList<server_client::Media> Library::selectedImages() const
{
    QList<server_client::Media> images;
    for (const server_client::Media& image : m_images)
    {
        if (m_selectedImageIds.contains(image.id))
        {
            images.append(image);
        }
    }

    return images;
}

void Library::setSelection(const QSet<int>& imageIds)
{
    if (imageIds == m_selectedImageIds)
    {
        return;
    }

    const QSet<int> changed = (imageIds - m_selectedImageIds) + (m_selectedImageIds - imageIds);
    m_selectedImageIds = imageIds;
    int firstRow = -1;
    int lastRow = -1;
    for (int row = 0; row < count(); ++row)
    {
        if (changed.contains(m_images.at(row).id))
        {
            firstRow = firstRow < 0 ? row : firstRow;
            lastRow = row;
        }
    }

    if (firstRow >= 0)
    {
        Q_EMIT dataChanged(index(firstRow), index(lastRow), {SelectedRole});
    }

    Q_EMIT selectionChanged();
}

void Library::setSelecting(bool selecting)
{
    if (selecting != m_selecting)
    {
        m_selecting = selecting;
        Q_EMIT selectingChanged();
    }
}

int Library::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant Library::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
    {
        return {};
    }

    const server_client::Media& image = m_images.at(index.row());
    switch (role)
    {
    case FileNameRole:
    case Qt::DisplayRole:
        return image.originalFilename;
    case ThumbnailUrlRole:
        return isLoggedIn() ? m_connection->client()->thumbnailUrl(image.thumbnailLink, ThumbnailSize::Small) : QUrl();
    case LargeThumbnailUrlRole:
        return isLoggedIn() ? m_connection->client()->thumbnailUrl(image.thumbnailLink, ThumbnailSize::Large) : QUrl();
    case TakenAtRole:
        return image.takenAt;
    case WidthRole:
        return image.width;
    case HeightRole:
        return image.height;
    case SelectedRole:
        return m_selectedImageIds.contains(image.id);
    case IsVideoRole:
        return image.mediaKind == server_client::MediaKind::Video;
    case DurationTextRole:
        return image.mediaKind == server_client::MediaKind::Video ? utils::durationText(image.durationMs) : QString();
    default:
        return {};
    }
}

QHash<int, QByteArray> Library::roleNames() const
{
    return {
        {FileNameRole, "fileName"},
        {ThumbnailUrlRole, "thumbnailUrl"},
        {LargeThumbnailUrlRole, "largeThumbnailUrl"},
        {TakenAtRole, "takenAt"},
        {WidthRole, "mediaWidth"},
        {HeightRole, "mediaHeight"},
        {SelectedRole, "selected"},
        {IsVideoRole, "isVideo"},
        {DurationTextRole, "durationText"},
    };
}

// After an error the grid stops asking; a new search or reload() tries again.
bool Library::canFetchMore(const QModelIndex& parent) const
{
    return !parent.isValid() && !m_complete && !m_loading && m_errorMessage.isEmpty() && isLoggedIn();
}

void Library::fetchMore(const QModelIndex& parent)
{
    if (canFetchMore(parent))
    {
        loadPage(m_nextCursor);
    }
}

bool Library::isLoggedIn() const
{
    return m_connection->state() == connection::Connection::State::LoggedIn && m_connection->client() != nullptr;
}

void Library::loadPage(const QString& cursor)
{
    setLoading(true);
    const int searchNumber = m_searchNumber;
    m_connection->client()
        ->searchMedia(queryFor(cursor))
        .then(this, [this, searchNumber](const Result<MediaPage>& page) {
            if (searchNumber != m_searchNumber)
            {
                return;  // the user has searched for something else since
            }

            if (!page.has_value())
            {
                setErrorMessage(server_client::describeError(page.error()));
                setLoading(false);
                return;
            }

            addPage(*page);
            if (page->total.has_value())
            {
                setTotalCount(*page->total);
            }
        });
}

void Library::setTotalCount(int totalCount)
{
    if (totalCount != m_totalCount)
    {
        m_totalCount = totalCount;
        Q_EMIT totalCountChanged();
    }
}

// The next page's cursor is kept before anyone hears of the new images: the grid asks for more as soon as
// they arrive.
void Library::addPage(const server_client::MediaPage& page)
{
    m_nextCursor = page.nextCursor;
    m_complete = page.nextCursor.isEmpty();
    setLoading(false);
    m_effectiveQuery = page.effectiveQuery;
    if (m_content == Content::Album && m_images.isEmpty() && page.items.isEmpty())
    {
        setErrorMessage(i18nc("@info", "The album has no photos or videos any more."));
    }

    if (!page.items.isEmpty())
    {
        beginInsertRows({}, count(), count() + static_cast<int>(page.items.size()) - 1);
        m_images.append(page.items);
        endInsertRows();
        Q_EMIT countChanged();
    }
}

// The old search's next page is forgotten before the grid hears of the reset: the grid asks for more as soon
// as it is empty, and must not get the old search's next page then.
void Library::clearMedia()
{
    stopMoving();
    m_nextCursor.clear();
    m_complete = true;
    const bool hadSelection = !m_selectedImageIds.isEmpty();
    m_selectedImageIds.clear();
    m_rangeStartRow = -1;
    if (!m_images.isEmpty())
    {
        beginResetModel();
        m_images.clear();
        endResetModel();
        Q_EMIT countChanged();
    }

    if (hadSelection)
    {
        Q_EMIT selectionChanged();
    }
}

void Library::setLoading(bool loading)
{
    if (loading != m_loading)
    {
        m_loading = loading;
        Q_EMIT loadingChanged();
    }
}

void Library::setErrorMessage(const QString& message)
{
    if (message != m_errorMessage)
    {
        m_errorMessage = message;
        Q_EMIT errorMessageChanged();
    }
}

server_client::MediaQuery Library::queryFor(const QString& cursor) const
{
    server_client::MediaQuery query;
    query.text = m_searchText;
    query.limit = pageSize;
    query.cursor = cursor;
    if (m_content == Content::Album)
    {
        query.album = m_albumName;
        query.sortBy = SortBy::Album;
        query.includeHidden = true;
        return query;
    }

    switch (m_order)
    {
    case Order::NewestFirst:
        break;  // the server's default: by date taken, newest first
    case Order::OldestFirst:
        query.order = SortOrder::Ascending;
        break;
    case Order::RecentlyAdded:
        query.sortBy = SortBy::ImportedAt;
        break;
    case Order::Random:
        query.sortBy = SortBy::Random;
        query.seed = m_randomSeed;
        break;
    }

    return query;
}

}  // namespace photobook::library
