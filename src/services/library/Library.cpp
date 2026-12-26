/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Library.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <utility>

#include <KLocalizedString>
#include <QFuture>
#include <QLocale>
#include <QRandomGenerator>

#include "ErrorMessages.hpp"
#include "utils/Duration.hpp"

namespace
{

using namespace photobook::server_client;

// The user's search, then the tab's filter: terms of their own, so that an error's position stays in the user's text
QString withTabQuery(const QString& search, const QString& tabQuery)
{
    return search.isEmpty() ? tabQuery : tabQuery.isEmpty() ? search : search + QLatin1Char(' ') + tabQuery;
}

// As the tabs keep them in the settings: words, so the config file stays readable
const QList<std::pair<photobook::library::Library::Order, QString>> orderWords{
    {photobook::library::Library::Order::NewestFirst, QStringLiteral("newest_first")},
    {photobook::library::Library::Order::OldestFirst, QStringLiteral("oldest_first")},
    {photobook::library::Library::Order::RecentlyAdded, QStringLiteral("recently_added")},
    {photobook::library::Library::Order::Random, QStringLiteral("random")},
};

QList<int> idsOf(const QList<Media>& media)
{
    QList<int> ids;
    for (const Media& item : media)
    {
        ids.append(item.id);
    }

    return ids;
}

}  // namespace

namespace photobook::library
{

Library::Grouping Library::groupingFromWord(const QString& word)
{
    if (word == QLatin1String("year"))
    {
        return Grouping::Year;
    }

    return word == QLatin1String("month") ? Grouping::Month : Grouping::None;
}

QString Library::wordOf(Grouping grouping)
{
    switch (grouping)
    {
    case Grouping::Year:
        return QStringLiteral("year");
    case Grouping::Month:
        return QStringLiteral("month");
    case Grouping::None:
        break;
    }

    return {};
}

Library::Order Library::orderFromWord(const QString& word)
{
    const auto found = std::ranges::find(orderWords, word, &std::pair<Order, QString>::second);
    return found != orderWords.end() ? found->first : Order::NewestFirst;
}

QString Library::wordOf(Order order)
{
    return std::ranges::find(orderWords, order, &std::pair<Order, QString>::first)->second;
}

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

// The same order again is no choice: random does not shuffle again.
void Library::showTab(const QString& query, const QString& text, Order order)
{
    Q_ASSERT(m_content == Content::Search);
    const QString searchText = text.trimmed();
    const bool otherSearch = searchText != m_searchText || order != m_order;
    if (!otherSearch && query == m_tabQuery)
    {
        return;
    }

    m_tabQuery = query;
    m_searchText = searchText;
    m_order = order;
    reload();
    if (otherSearch)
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
    if (m_connection->loggedInClient() == nullptr)
    {
        setSelecting(false);
        return;
    }

    if (m_content == Content::Album && m_albumName.isEmpty())
    {
        return;
    }

    setAllLoaded(false);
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

Library::Grouping Library::grouping() const
{
    return m_grouping;
}

void Library::setGrouping(Grouping grouping)
{
    if (grouping == m_grouping)
    {
        return;
    }

    m_grouping = grouping;
    if (!m_media.isEmpty())
    {
        Q_EMIT dataChanged(index(0), index(count() - 1), {GroupRole});
    }

    Q_EMIT groupingChanged();
}

bool Library::isLoading() const
{
    return m_loading;
}

QString Library::errorMessage() const
{
    return m_errorMessage;
}

int Library::count() const
{
    return static_cast<int>(m_media.size());
}

std::optional<server_client::Media> Library::mediaAt(int row) const
{
    if (row < 0 || row >= count())
    {
        return std::nullopt;
    }

    return m_media.at(row);
}

int Library::totalCount() const
{
    return m_totalCount;
}

bool Library::hasMoreToLoad() const
{
    return !m_allLoaded;
}

void Library::replaceMedia(const server_client::Media& media)
{
    const auto found = std::ranges::find(m_media, media.id, &server_client::Media::id);
    if (found == m_media.end())
    {
        return;
    }

    *found = media;
    const QModelIndex changed = index(static_cast<int>(std::distance(m_media.begin(), found)));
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
    const std::optional<server_client::Media> media = mediaAt(row);
    if (!media.has_value())
    {
        return;
    }

    QSet<int> selection = m_selectedMediaIds;
    if (!selection.remove(media->id))
    {
        selection.insert(media->id);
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

    const int start = m_rangeStartRow >= 0 ? m_rangeStartRow : row;  // no start yet: this one alone
    QSet<int> selection = addToSelection ? m_selectedMediaIds : QSet<int>();
    for (int rangeRow = std::min(start, row); rangeRow <= std::max(start, row); ++rangeRow)
    {
        selection.insert(m_media.at(rangeRow).id);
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
    if (!m_selectedMediaIds.isEmpty())
    {
        return selectedMedia();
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

int Library::chosenCount(int row) const
{
    return static_cast<int>(chosenMedia(row).size());
}

void Library::deleteChosenMedia(int row)
{
    deleteMedia(chosenMedia(row));
}

void Library::deleteItem(const server_client::Media& media)
{
    deleteMedia({media});
}

int Library::selectedCount() const
{
    return static_cast<int>(m_selectedMediaIds.size());
}

bool Library::tooManySelected() const
{
    return selectedCount() > maximumChangedItems();
}

int Library::maximumChangedItems() const
{
    return server_client::maximumChangedItems;
}

bool Library::isDeleting() const
{
    return m_deleting;
}

void Library::deleteMedia(const QList<server_client::Media>& media)
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (m_deleting || media.isEmpty() || client == nullptr)
    {
        return;
    }

    const QList<int> mediaIds = idsOf(media);

    setDeleting(true);
    // Which variants take over is known only as long as the item is there.
    QList<QFuture<Result<QList<server_client::Media>>>> answers;
    for (const server_client::Media& item : media)
    {
        if (item.variantCount > 0)
        {
            answers.append(client->mediaVariants(item.id));
        }
    }

    if (answers.isEmpty())
    {
        deleteNow(mediaIds, {});
        return;
    }

    QtFuture::whenAll(answers.begin(), answers.end())
        .then(this, [this, mediaIds](const QList<QFuture<Result<QList<server_client::Media>>>>& groups) {
            QList<QList<int>> variants;
            for (const auto& group : groups)
            {
                variants.append(idsOf(group.result().value_or(QList<server_client::Media>())));
            }

            deleteNow(mediaIds, variants);
        });
}

void Library::deleteNow(const QList<int>& mediaIds, const QList<QList<int>>& variants)
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        setDeleting(false);
        return;
    }

    client->deleteMedia(mediaIds).then(this, [this, mediaIds, variants](const Result<int>& deleted) {
        if (!deleted.has_value())
        {
            setDeleting(false);
            Q_EMIT deleteFailed(i18nc(
                "@info %1 is the reason", "Nothing was deleted: %1", server_client::describeError(deleted.error())));
            return;
        }

        dropDeleted(mediaIds, variants, [this, mediaIds, variants]() {
            setDeleting(false);
            Q_EMIT mediaDeleted(mediaIds, variants);
        });
    });
}

void Library::takeDeleted(const QList<int>& mediaIds, const QList<QList<int>>& variants)
{
    dropDeleted(mediaIds, variants, []() {});
}

// The rows of those with variants stay until the next variant takes their place; one that could not be replaced goes
// all the same.
void Library::dropDeleted(const QList<int>& mediaIds,
                          const QList<QList<int>>& variants,
                          const std::function<void()>& finished)
{
    QList<QFuture<void>> placed;
    for (const QList<int>& group : variants)
    {
        const auto left = std::ranges::find_if(group, [&mediaIds](int mediaId) { return !mediaIds.contains(mediaId); });
        if (left != group.end())
        {
            placed.append(placeVariants(group, {*left}));
        }
    }

    const auto dropRows = [this, mediaIds, finished]() {
        removeMedia(mediaIds);
        finished();
    };
    if (placed.isEmpty())
    {
        dropRows();
        return;
    }

    QtFuture::whenAll(placed.begin(), placed.end()).then(this, [dropRows](const QList<QFuture<void>>&) { dropRows(); });
}

void Library::linkSelected()
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    const QList<int> mediaIds = idsOf(selectedMedia());
    if (m_linking || mediaIds.size() < 2 || client == nullptr)
    {
        return;
    }

    setLinking(true);
    client->linkVariants(mediaIds).then(this, [this, mediaIds](const Result<QList<server_client::Media>>& variants) {
        setLinking(false);
        if (!variants.has_value())
        {
            Q_EMIT linkFailed(i18nc(
                "@info %1 is the reason", "Nothing was linked: %1", server_client::describeError(variants.error())));
            return;
        }

        clearSelection();  // else the next ones would be linked to these
        QList<int> linked = idsOf(*variants);
        std::ranges::copy_if(
            mediaIds, std::back_inserter(linked), [&linked](int mediaId) { return !linked.contains(mediaId); });
        Q_EMIT regrouped(linked, {mediaIds.first()});
    });
}

bool Library::isLinking() const
{
    return m_linking;
}

void Library::setLinking(bool linking)
{
    if (linking != m_linking)
    {
        m_linking = linking;
        Q_EMIT linkingChanged();
    }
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
        if (gone.contains(m_media.at(row).id))
        {
            rows.append(row);
        }
    }

    if (rows.isEmpty())
    {
        return;
    }

    // Everything else first: whoever hears of a removed row finds the rest as it will be.
    const bool hadSelected = m_selectedMediaIds.intersects(gone);
    m_selectedMediaIds -= gone;
    m_rangeStartRow = -1;
    const bool countKnown = m_totalCount >= 0;
    if (countKnown)
    {
        m_totalCount = std::max(0, m_totalCount - static_cast<int>(rows.size()));
    }

    // Neighbours together: each removal moves the rest of the list.
    for (qsizetype end = rows.size(); end > 0;)
    {
        qsizetype begin = end - 1;
        while (begin > 0 && rows.at(begin - 1) == rows.at(begin) - 1)
        {
            --begin;
        }

        beginRemoveRows({}, rows.at(begin), rows.at(end - 1));
        m_media.remove(rows.at(begin), end - begin);
        endRemoveRows();
        end = begin;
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

// The list's own search, over these variants only, once per group.
QFuture<void> Library::placeVariants(const QList<int>& mediaIds, const QList<int>& askWith)
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr || std::ranges::none_of(mediaIds, [this](int mediaId) { return rowOf(mediaId) >= 0; }))
    {
        return QtFuture::makeReadyVoidFuture();
    }

    QList<QFuture<Result<MediaPage>>> answers;
    for (const int mediaId : askWith)
    {
        server_client::MediaQuery query = queryFor({});
        query.variantsOf = mediaId;
        answers.append(client->searchMedia(query));
    }

    return QtFuture::whenAll(answers.begin(), answers.end())
        .then(this, [this, mediaIds, search = m_searchNumber](const QList<QFuture<Result<MediaPage>>>& pages) {
            if (search != m_searchNumber)
            {
                return;  // a newer search has them right already
            }

            QList<server_client::Media> shown;
            for (const QFuture<Result<MediaPage>>& page : pages)
            {
                if (!page.result().has_value())
                {
                    return;  // the list stays as it is until its next search
                }

                shown.append(page.result()->items);
            }

            replaceRows(mediaIds, shown);
            Q_EMIT variantsPlaced();
        });
}

// The first row they had stays, with the item it showed if that still shows; the others stand beside it.
void Library::replaceRows(const QList<int>& mediaIds, const QList<server_client::Media>& shown)
{
    const auto isOne = [&mediaIds](const server_client::Media& media) { return mediaIds.contains(media.id); };
    const auto first = std::ranges::find_if(m_media, isOne);
    if (first == m_media.end())
    {
        return;
    }

    const int row = static_cast<int>(std::distance(m_media.begin(), first));
    QList<int> gone;
    std::ranges::copy_if(mediaIds, std::back_inserter(gone), [this, row](int mediaId) { return rowOf(mediaId) > row; });
    if (shown.isEmpty())
    {
        gone.append(m_media.at(row).id);
    }

    removeMedia(gone);
    if (shown.isEmpty())
    {
        return;
    }

    QList<server_client::Media> inOrder = shown;
    const auto same = std::ranges::find(inOrder, m_media.at(row).id, &server_client::Media::id);
    if (same != inOrder.end())
    {
        std::rotate(inOrder.begin(), same, std::next(same));
    }

    const int previousId = std::exchange(m_media[row], inOrder.takeFirst()).id;
    Q_EMIT dataChanged(index(row), index(row));
    if (previousId != m_media.at(row).id && m_selectedMediaIds.remove(previousId))
    {
        Q_EMIT selectionChanged();
    }

    if (!inOrder.isEmpty())
    {
        insertRows(row + 1, inOrder);
        if (m_totalCount >= 0)
        {
            setTotalCount(m_totalCount + static_cast<int>(inOrder.size()));
        }
    }

    Q_EMIT countChanged();
}

bool Library::startMove(int row)
{
    // A selected item takes the selection along, any other moves alone.
    const std::optional<server_client::Media> dragged = mediaAt(row);
    if (m_content != Content::Album || m_changingAlbum || m_movingMediaId >= 0 || !dragged.has_value() ||
        m_connection->loggedInClient() == nullptr)
    {
        return false;
    }

    const bool withSelection = m_selectedMediaIds.contains(dragged->id);
    if (withSelection && tooManySelected())
    {
        Q_EMIT albumChangeFailed(
            i18nc("@info %1 is the most files", "At most %1 files can be moved at once.", maximumChangedItems()));
        return false;
    }

    m_moveStart = m_media;
    m_moving = withSelection ? selectedMedia() : QList{*dragged};
    m_movingMediaId = dragged->id;
    m_rangeStartRow = -1;
    for (const server_client::Media& media : std::as_const(m_moving))
    {
        const int other = media.id == m_movingMediaId ? -1 : rowOf(media.id);
        if (other >= 0)
        {
            beginRemoveRows({}, other, other);
            m_media.removeAt(other);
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
        place + 1 < count() ? std::optional(m_media.at(place + 1).id) : std::nullopt;
    const qsizetype countBefore = count();
    const auto dragged = std::ranges::find(moving, draggedId, &server_client::Media::id);
    insertRows(place + 1, QList(std::next(dragged), moving.end()));
    insertRows(place, QList(moving.begin(), dragged));
    if (!beforeMediaId.has_value() && !m_allLoaded)
    {
        // The album's end is not loaded yet: they show again with its last page.
        const int first = rowOf(moving.first().id);
        beginRemoveRows({}, first, first + static_cast<int>(moving.size()) - 1);
        m_media.remove(first, moving.size());
        endRemoveRows();
    }

    if (count() != countBefore)
    {
        Q_EMIT countChanged();
    }

    Q_EMIT movingChanged();

    if (std::ranges::equal(m_media, previous, {}, &server_client::Media::id, &server_client::Media::id))
    {
        return;  // dropped where they were
    }

    const QList<int> mediaIds = idsOf(moving);

    setChangingAlbum(true);
    m_connection->loggedInClient()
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
    const server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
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
        urls.append(client->thumbnailUrl(media.thumbnailLink, server_client::ThumbnailSize::Small));
    }

    return urls;
}

void Library::removeChosenFromAlbum(int row)
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    const QList<server_client::Media> chosen = chosenMedia(row);
    if (m_content != Content::Album || m_changingAlbum || chosen.isEmpty() || client == nullptr)
    {
        return;
    }

    const QList<int> mediaIds = idsOf(chosen);

    setChangingAlbum(true);
    const server_client::TagChanges changes{{}, {QStringLiteral("album:") + m_albumName}};
    client->changeMediaTags(mediaIds, changes)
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

bool Library::allLoaded() const
{
    return m_allLoaded;
}

int Library::imageCount() const
{
    return static_cast<int>(
        std::ranges::count(m_media, server_client::MediaKind::Image, &server_client::Media::mediaKind));
}

int Library::videoCount() const
{
    return count() - imageCount();
}

QDateTime Library::firstTakenAt() const
{
    const auto first = std::ranges::min_element(m_media, {}, &server_client::Media::takenAt);
    return first == m_media.end() ? QDateTime() : first->takenAt;
}

QDateTime Library::lastTakenAt() const
{
    const auto last = std::ranges::max_element(m_media, {}, &server_client::Media::takenAt);
    return last == m_media.end() ? QDateTime() : last->takenAt;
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
    const auto found = std::ranges::find(m_media, mediaId, &server_client::Media::id);
    return found == m_media.end() ? -1 : static_cast<int>(std::distance(m_media.begin(), found));
}

void Library::moveRowTo(int from, int to)
{
    if (from != to)
    {
        beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
        m_media.move(from, to);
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
            m_media.insert(row + offset, media.at(offset));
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
    for (const server_client::Media& item : std::as_const(m_media))
    {
        if (!known.contains(item.id))
        {
            restored.append(item);
        }
    }

    beginResetModel();
    m_media = restored;
    endResetModel();
    Q_EMIT countChanged();
}

QList<server_client::Media> Library::selectedMedia() const
{
    QList<server_client::Media> selected;
    for (const server_client::Media& item : m_media)
    {
        if (m_selectedMediaIds.contains(item.id))
        {
            selected.append(item);
        }
    }

    return selected;
}

void Library::setSelection(const QSet<int>& mediaIds)
{
    if (mediaIds == m_selectedMediaIds)
    {
        return;
    }

    const QSet<int> changed = (mediaIds - m_selectedMediaIds) + (m_selectedMediaIds - mediaIds);
    m_selectedMediaIds = mediaIds;
    int firstRow = -1;
    int lastRow = -1;
    for (int row = 0; row < count(); ++row)
    {
        if (changed.contains(m_media.at(row).id))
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

    const server_client::Media& media = m_media.at(index.row());
    const server_client::ServerClient* client = m_connection->loggedInClient();
    switch (role)
    {
    case FileNameRole:
    case Qt::DisplayRole:
        return media.originalFilename;
    case ThumbnailUrlRole:
        return client != nullptr ? client->thumbnailUrl(media.thumbnailLink, ThumbnailSize::Small) : QUrl();
    case LargeThumbnailUrlRole:
        return client != nullptr ? client->thumbnailUrl(media.thumbnailLink, ThumbnailSize::Large) : QUrl();
    case TakenAtRole:
        return media.takenAt;
    case WidthRole:
        return media.width;
    case HeightRole:
        return media.height;
    case SelectedRole:
        return m_selectedMediaIds.contains(media.id);
    case IsVideoRole:
        return media.mediaKind == server_client::MediaKind::Video;
    case DurationTextRole:
        return media.mediaKind == server_client::MediaKind::Video ? utils::durationText(media.durationMs) : QString();
    case VariantCountRole:
        return media.variantCount;
    case GroupRole:
        return groupOf(media);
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
        {VariantCountRole, "variantCount"},
        {GroupRole, "group"},
    };
}

// The year as digits only: as a number, the locale would write 2024 as "2,024".
QString Library::groupOf(const server_client::Media& media) const
{
    if (m_grouping == Grouping::None || m_order == Order::Random)
    {
        return {};
    }

    const QDate date = m_order == Order::RecentlyAdded ? media.importedAt.toLocalTime().date() : media.takenAt.date();
    const QString year = QString::number(date.year());
    if (m_grouping == Grouping::Year)
    {
        return year;
    }

    return i18nc(
        "@title a month of a year, e.g. March 2024", "%1 %2", QLocale().standaloneMonthName(date.month()), year);
}

// After an error the grid stops asking; a new search or reload() tries again.
bool Library::canFetchMore(const QModelIndex& parent) const
{
    return !parent.isValid() && !m_allLoaded && !m_loading && m_errorMessage.isEmpty() &&
           m_connection->loggedInClient() != nullptr;
}

void Library::fetchMore(const QModelIndex& parent)
{
    if (canFetchMore(parent))
    {
        loadPage(m_nextCursor);
    }
}

void Library::loadPage(const QString& cursor)
{
    setLoading(true);
    const int searchNumber = m_searchNumber;
    m_connection->loggedInClient()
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

// The next page's cursor is kept before anyone hears of the new media: the grid asks for more as soon as
// they arrive.
void Library::addPage(const server_client::MediaPage& page)
{
    m_nextCursor = page.nextCursor;
    setAllLoaded(page.nextCursor.isEmpty());
    setLoading(false);
    if (m_content == Content::Album && m_media.isEmpty() && page.items.isEmpty())
    {
        setErrorMessage(i18nc("@info", "The album has no photos or videos any more."));
    }

    // Some may be here already: placeVariants() does not know their place in the order.
    QList<server_client::Media> added;
    std::ranges::copy_if(page.items, std::back_inserter(added), [this](const server_client::Media& media) {
        return rowOf(media.id) < 0;
    });
    if (!added.isEmpty())
    {
        insertRows(count(), added);
        Q_EMIT countChanged();
    }
}

// The old search's next page is forgotten before the grid hears of the reset: the grid asks for more as soon
// as it is empty, and must not get the old search's next page then.
void Library::clearMedia()
{
    stopMoving();
    m_nextCursor.clear();
    setAllLoaded(true);
    const bool hadSelection = !m_selectedMediaIds.isEmpty();
    m_selectedMediaIds.clear();
    m_rangeStartRow = -1;
    if (!m_media.isEmpty())
    {
        beginResetModel();
        m_media.clear();
        endResetModel();
        Q_EMIT countChanged();
    }

    if (hadSelection)
    {
        Q_EMIT selectionChanged();
    }
}

void Library::setAllLoaded(bool allLoaded)
{
    if (allLoaded != m_allLoaded)
    {
        m_allLoaded = allLoaded;
        Q_EMIT allLoadedChanged();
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
        return query;
    }

    query.text = withTabQuery(m_searchText, m_tabQuery);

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
