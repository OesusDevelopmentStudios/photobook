/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Albums.hpp"

#include <algorithm>

#include <KLocalizedString>

#include "ErrorMessages.hpp"

namespace
{

using photobook::library::Albums;
using photobook::server_client::Album;

// As the tabs keep them in the settings: words, so the config file stays readable
const QList<std::pair<Albums::Sort, QString>> sortWords{
    {Albums::Sort::RecentlyChanged, QStringLiteral("recently_changed")},
    {Albums::Sort::NewestFirst, QStringLiteral("newest_first")},
    {Albums::Sort::OldestFirst, QStringLiteral("oldest_first")},
    {Albums::Sort::LargestFirst, QStringLiteral("largest_first")},
    {Albums::Sort::SmallestFirst, QStringLiteral("smallest_first")},
    {Albums::Sort::Name, QStringLiteral("name")},
};

QString categoryOf(const Album& album)
{
    const QString prefix = QStringLiteral("category:");
    const auto tag = std::ranges::find_if(album.tags, [&prefix](const QString& tag) { return tag.startsWith(prefix); });
    return tag != album.tags.end() ? tag->mid(prefix.size()) : QString();
}

photobook::server_client::AlbumQuery queryFor(const QString& text, Albums::Sort sort)
{
    using photobook::server_client::AlbumSortBy;
    using photobook::server_client::SortOrder;
    switch (sort)
    {
    case Albums::Sort::NewestFirst:
        return {text, AlbumSortBy::TakenAt, SortOrder::Descending};
    case Albums::Sort::OldestFirst:
        return {text, AlbumSortBy::TakenAt, SortOrder::Ascending};
    case Albums::Sort::LargestFirst:
        return {text, AlbumSortBy::MediaCount, SortOrder::Descending};
    case Albums::Sort::SmallestFirst:
        return {text, AlbumSortBy::MediaCount, SortOrder::Ascending};
    case Albums::Sort::Name:
        return {text, AlbumSortBy::Name, SortOrder::Ascending};
    case Albums::Sort::RecentlyChanged:
        break;
    }

    return {text, AlbumSortBy::LastChanged, SortOrder::Descending};
}

}  // namespace

namespace photobook::library
{

Albums::Sort Albums::sortFromWord(const QString& word)
{
    if (word == QLatin1String("size"))
    {
        return Sort::LargestFirst;
    }

    const auto found = std::ranges::find(sortWords, word, &std::pair<Sort, QString>::second);
    return found != sortWords.end() ? found->first : Sort::RecentlyChanged;
}

QString Albums::wordOf(Sort sort)
{
    return std::ranges::find(sortWords, sort, &std::pair<Sort, QString>::first)->second;
}

Albums::Grouping Albums::groupingFromWord(const QString& word)
{
    if (word == QLatin1String("year"))
    {
        return Grouping::Year;
    }

    return word == QLatin1String("category") ? Grouping::Category : Grouping::None;
}

QString Albums::wordOf(Grouping grouping)
{
    switch (grouping)
    {
    case Grouping::Year:
        return QStringLiteral("year");
    case Grouping::Category:
        return QStringLiteral("category");
    case Grouping::None:
        break;
    }

    return {};
}

Albums::Albums(connection::Connection* connection, settings::Settings* settings, QObject* parent)
    : QAbstractListModel(parent)
    , m_connection(connection)
{
    settings->removeShowAlbumsWithHiddenMedia();  // the switch of the app before the library tabs
    connect(m_connection, &connection::Connection::stateChanged, this, &Albums::reload);
    reload();
}

void Albums::reload()
{
    const int loadNumber = ++m_loadNumber;
    setErrorMessage({});
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        setLoading(false);
        stopSelecting();
        setAlbums({});
        return;
    }

    setLoading(true);
    // The user's search, then the tab's filter: terms of their own, so that an error's position stays in the search
    const QString text = m_tabQuery.isEmpty()     ? m_searchText
                         : m_searchText.isEmpty() ? m_tabQuery
                                                  : m_searchText + QLatin1Char(' ') + m_tabQuery;
    client->albums(queryFor(text, m_sort))
        .then(this, [this, loadNumber](const server_client::Result<QList<Album>>& answer) {
            if (loadNumber != m_loadNumber)
            {
                return;
            }

            setLoading(false);
            if (!answer.has_value())
            {
                setErrorMessage(server_client::describeError(answer.error()));
                return;  // the albums shown before stay
            }

            setAlbums(*answer);
        });
}

Albums::Sort Albums::sort() const
{
    return m_sort;
}

void Albums::setSort(Sort sort)
{
    if (sort == m_sort)
    {
        return;
    }

    const Grouping shownBefore = shownGrouping();
    m_sort = sort;
    reload();
    Q_EMIT sortChanged();
    followShownGrouping(shownBefore);
}

Albums::Grouping Albums::grouping() const
{
    return m_grouping;
}

void Albums::setGrouping(Grouping grouping)
{
    if (grouping == m_grouping)
    {
        return;
    }

    m_grouping = grouping;
    arrangeAgain();
    Q_EMIT groupingChanged();
}

Albums::Grouping Albums::shownGrouping() const
{
    const bool byDate = m_sort == Sort::NewestFirst || m_sort == Sort::OldestFirst;
    return m_grouping == Grouping::Year && !byDate ? Grouping::None : m_grouping;
}

void Albums::showTab(const QString& query, const QString& text, Sort sort)
{
    const QString searched = text.trimmed();
    const bool otherSearch = searched != m_searchText;
    const bool otherSort = sort != m_sort;
    const bool otherTab = query != m_tabQuery;
    if (!otherSearch && !otherSort && !otherTab)
    {
        return;
    }

    const Grouping shownBefore = shownGrouping();
    m_tabQuery = query;
    m_searchText = searched;
    m_sort = sort;
    if (otherSearch || otherTab)
    {
        clearSelection();
    }

    reload();
    if (otherSearch)
    {
        Q_EMIT searchTextChanged();
    }

    if (otherSort)
    {
        Q_EMIT sortChanged();
        followShownGrouping(shownBefore);
    }
}

QString Albums::searchText() const
{
    return m_searchText;
}

void Albums::search(const QString& text)
{
    const QString searched = text.trimmed();
    if (searched == m_searchText)
    {
        return;
    }

    m_searchText = searched;
    clearSelection();
    reload();
    Q_EMIT searchTextChanged();
}

bool Albums::isLoading() const
{
    return m_loading;
}

QString Albums::errorMessage() const
{
    return m_errorMessage;
}

int Albums::count() const
{
    return static_cast<int>(m_albums.size());
}

std::optional<server_client::Album> Albums::albumAt(int row) const
{
    if (row < 0 || row >= count())
    {
        return std::nullopt;
    }

    return m_albums.at(row);
}

int Albums::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant Albums::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
    {
        return {};
    }

    const Album& album = m_albums.at(index.row());
    const server_client::ServerClient* client = m_connection->loggedInClient();
    switch (role)
    {
    case TagRole:
        return album.tag;
    case NameRole:
    case Qt::DisplayRole:
        return album.name;
    case MediaCountRole:
        return album.mediaCount;
    case CoverUrlRole:
        return client != nullptr ? client->thumbnailUrl(album.coverThumbnailLink, server_client::ThumbnailSize::Small)
                                 : QUrl();
    case LargeCoverUrlRole:
        return client != nullptr ? client->thumbnailUrl(album.coverThumbnailLink, server_client::ThumbnailSize::Large)
                                 : QUrl();
    case GroupRole:
        return groupOf(album);
    case SelectedRole:
        return m_selectedTags.contains(album.tag);
    default:
        return {};
    }
}

QHash<int, QByteArray> Albums::roleNames() const
{
    return {
        {TagRole, "tag"},
        {NameRole, "name"},
        {MediaCountRole, "mediaCount"},
        {CoverUrlRole, "coverUrl"},
        {LargeCoverUrlRole, "largeCoverUrl"},
        {GroupRole, "group"},
        {SelectedRole, "selected"},
    };
}

void Albums::replaceAlbums(const QList<Album>& albums)
{
    for (const Album& album : albums)
    {
        const auto received = std::ranges::find(m_received, album.tag, &Album::tag);
        if (received != m_received.end())
        {
            *received = album;
        }
    }

    const QList<Album> shown = arranged(m_received);
    if (!std::ranges::equal(shown, m_albums, {}, &Album::tag, &Album::tag))
    {
        showAlbums(shown);  // another category moved some
        return;
    }

    if (shown != m_albums)
    {
        m_albums = shown;
        Q_EMIT dataChanged(index(0), index(count() - 1));
        if (!m_selectedTags.isEmpty())
        {
            Q_EMIT selectionChanged();
        }
    }
}

void Albums::startSelecting()
{
    setSelecting(true);
}

void Albums::stopSelecting()
{
    clearSelection();
    setSelecting(false);
}

bool Albums::isSelecting() const
{
    return m_selecting;
}

void Albums::toggleSelected(int row)
{
    const std::optional<Album> album = albumAt(row);
    if (!album.has_value())
    {
        return;
    }

    QSet<QString> selection = m_selectedTags;
    if (!selection.remove(album->tag))
    {
        selection.insert(album->tag);
    }

    m_rangeStartTag = album->tag;
    setSelecting(true);
    setSelection(selection);
}

void Albums::selectRange(int row, bool addToSelection)
{
    if (row < 0 || row >= count())
    {
        return;
    }

    const int startRow = rowOf(m_rangeStartTag);
    const int start = startRow >= 0 ? startRow : row;  // no start yet, or it is gone: this one alone
    QSet<QString> selection = addToSelection ? m_selectedTags : QSet<QString>();
    for (int rangeRow = std::min(start, row); rangeRow <= std::max(start, row); ++rangeRow)
    {
        selection.insert(m_albums.at(rangeRow).tag);
    }

    m_rangeStartTag = m_albums.at(start).tag;
    setSelecting(true);
    setSelection(selection);
}

void Albums::clearSelection()
{
    m_rangeStartTag.clear();
    setSelection({});
}

QList<Album> Albums::selectedAlbums() const
{
    QList<Album> selected;
    for (const Album& album : m_albums)
    {
        if (m_selectedTags.contains(album.tag))
        {
            selected.append(album);
        }
    }

    return selected;
}

int Albums::selectedCount() const
{
    return static_cast<int>(m_selectedTags.size());
}

int Albums::rowOf(const QString& tag) const
{
    const auto found = std::ranges::find(m_albums, tag, &Album::tag);
    return found != m_albums.end() ? static_cast<int>(found - m_albums.begin()) : -1;
}

void Albums::setSelection(const QSet<QString>& tags)
{
    if (tags == m_selectedTags)
    {
        return;
    }

    m_selectedTags = tags;
    if (!m_albums.isEmpty())
    {
        Q_EMIT dataChanged(index(0), index(count() - 1), {SelectedRole});
    }

    Q_EMIT selectionChanged();
}

void Albums::setSelecting(bool selecting)
{
    if (selecting != m_selecting)
    {
        m_selecting = selecting;
        Q_EMIT selectingChanged();
    }
}

// The same albums again leave the grid as it is, scrolled where it was.
void Albums::setAlbums(const QList<Album>& albums)
{
    m_received = albums;
    const QList<Album> shown = arranged(albums);
    if (shown != m_albums)
    {
        showAlbums(shown);
        Q_EMIT countChanged();
    }
}

// In place of those before. Selected ones that are gone leave the selection.
void Albums::showAlbums(const QList<Album>& albums)
{
    const bool hadSelection = !m_selectedTags.isEmpty();
    beginResetModel();
    m_albums = albums;
    QSet<QString> stillSelected;
    for (const Album& album : selectedAlbums())
    {
        stillSelected.insert(album.tag);
    }

    m_selectedTags = stillSelected;
    endResetModel();
    if (hadSelection)
    {
        Q_EMIT selectionChanged();
    }
}

// Stable: within each category, as the server sorted them
QList<Album> Albums::arranged(QList<Album> albums) const
{
    if (shownGrouping() == Grouping::Category)
    {
        std::ranges::stable_sort(albums, [](const Album& one, const Album& other) {
            const QString first = categoryOf(one);
            const QString second = categoryOf(other);
            if (first.isEmpty() || second.isEmpty())
            {
                return second.isEmpty() && !first.isEmpty();
            }

            return QString::localeAwareCompare(first, second) < 0;
        });
    }

    return albums;
}

// In another order if needed, else only with other headings
void Albums::arrangeAgain()
{
    const QList<Album> shown = arranged(m_received);
    if (shown != m_albums)
    {
        showAlbums(shown);
    }
    else if (!m_albums.isEmpty())
    {
        Q_EMIT dataChanged(index(0), index(count() - 1), {GroupRole});
    }
}

// A new sort may show the years, or no longer.
void Albums::followShownGrouping(Grouping shownBefore)
{
    if (shownGrouping() != shownBefore)
    {
        arrangeAgain();
        Q_EMIT groupingChanged();
    }
}

QString Albums::groupOf(const Album& album) const
{
    switch (shownGrouping())
    {
    case Grouping::Year:
        return album.takenFrom.isValid() ? QString::number(album.takenFrom.date().year()) : QString();
    case Grouping::Category:
    {
        const QString category = categoryOf(album);
        return category.isEmpty() ? i18nc("@title the group of albums without a category", "No category") : category;
    }
    case Grouping::None:
        break;
    }

    return {};
}

void Albums::setLoading(bool loading)
{
    if (loading != m_loading)
    {
        m_loading = loading;
        Q_EMIT loadingChanged();
    }
}

void Albums::setErrorMessage(const QString& message)
{
    if (message != m_errorMessage)
    {
        m_errorMessage = message;
        Q_EMIT errorMessageChanged();
    }
}

}  // namespace photobook::library
