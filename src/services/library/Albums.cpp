/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Albums.hpp"

#include <algorithm>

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

    m_sort = sort;
    reload();
    Q_EMIT sortChanged();
}

void Albums::showTab(const QString& query, const QString& text, Sort sort)
{
    const QString searched = text.trimmed();
    const bool otherSearch = searched != m_searchText;
    const bool otherSort = sort != m_sort;
    if (!otherSearch && !otherSort && query == m_tabQuery)
    {
        return;
    }

    m_tabQuery = query;
    m_searchText = searched;
    m_sort = sort;
    reload();
    if (otherSearch)
    {
        Q_EMIT searchTextChanged();
    }

    if (otherSort)
    {
        Q_EMIT sortChanged();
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
    };
}

// The same albums again leave the grid as it is, scrolled where it was.
void Albums::setAlbums(const QList<Album>& albums)
{
    if (albums == m_albums)
    {
        return;
    }

    beginResetModel();
    m_albums = albums;
    endResetModel();
    Q_EMIT countChanged();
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
