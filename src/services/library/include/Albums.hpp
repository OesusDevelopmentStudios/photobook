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

// One per album: tag with an item the user may see. Loads at login and on reload(), empties at logout. The sort is
// remembered; the filter is not.
class Albums : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(Sort sort READ sort WRITE setSort NOTIFY sortChanged)
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filterTextChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countChanged)

public:
    enum class Sort
    {
        RecentlyChanged,  // the album with the latest addition first
        Name,
        Size,  // most media first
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
    // Only albums whose name or tag contains it, in any case; "_" and " " match each other.
    QString filterText() const;
    void setFilterText(const QString& text);

    bool isLoading() const;
    QString errorMessage() const;
    int count() const;                                           // shown, after the filter
    int totalCount() const;                                      // loaded, before the filter
    std::optional<server_client::Album> albumAt(int row) const;  // nothing for a row that is not there

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void sortChanged();
    void filterTextChanged();
    void loadingChanged();
    void errorMessageChanged();
    void countChanged();

private:
    void setAlbums(const QList<server_client::Album>& albums);
    void showAlbums();
    void setLoading(bool loading);
    void setErrorMessage(const QString& message);

    connection::Connection* m_connection;
    settings::Settings* m_settings;
    QList<server_client::Album> m_albums;
    QList<server_client::Album> m_shown;
    Sort m_sort = Sort::RecentlyChanged;
    QString m_filterText;
    bool m_loading = false;
    QString m_errorMessage;
    int m_loadNumber = 0;  // answers to an older load are ignored
};

}  // namespace photobook::library
