/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QAbstractListModel>
#include <QList>

#include "ApiTypes.hpp"
#include "Connection.hpp"
#include "Settings.hpp"

namespace photobook::library
{

// One per album with an item the user may see, as the server searches and sorts them. Loads at login, on reload() and
// for each new search or sort; empties at logout. The sort is remembered; the search is not.
class Albums : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(Sort sort READ sort WRITE setSort NOTIFY sortChanged)
    Q_PROPERTY(QString searchText READ searchText NOTIFY searchTextChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum class Sort
    {
        RecentlyChanged,  // the album with the latest addition first
        NewestFirst,      // by the oldest item of each
        OldestFirst,
        LargestFirst,  // most media first
        SmallestFirst,
        Name,
    };
    Q_ENUM(Sort)

    enum Role
    {
        TagRole = Qt::UserRole + 1,  // without "album:", e.g. "vacation_2015"
        NameRole,
        MediaCountRole,
        CoverUrlRole,  // the small thumbnail of the first image; loading it needs the login token
        LargeCoverUrlRole,
    };

    Albums(connection::Connection* connection, settings::Settings* settings, QObject* parent = nullptr);

    Q_INVOKABLE void reload();

    Sort sort() const;
    void setSort(Sort sort);
    // In the search syntax over the album tags; a word without namespace also finds part of a name or tag. Empty: all.
    QString searchText() const;
    Q_INVOKABLE void search(const QString& text);

    bool isLoading() const;
    QString errorMessage() const;
    int count() const;
    std::optional<server_client::Album> albumAt(int row) const;  // nothing for a row that is not there

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void sortChanged();
    void searchTextChanged();
    void loadingChanged();
    void errorMessageChanged();
    void countChanged();

private:
    void setAlbums(const QList<server_client::Album>& albums);
    void setLoading(bool loading);
    void setErrorMessage(const QString& message);

    connection::Connection* m_connection;
    settings::Settings* m_settings;
    QList<server_client::Album> m_albums;
    Sort m_sort = Sort::RecentlyChanged;
    QString m_searchText;
    bool m_loading = false;
    QString m_errorMessage;
    int m_loadNumber = 0;  // answers to an older load are ignored
};

}  // namespace photobook::library
