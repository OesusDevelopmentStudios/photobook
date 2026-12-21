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
    Q_PROPERTY(bool renaming READ isRenaming NOTIFY renamingChanged)  // waiting for the server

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

    // Gives it another tag, for everyone; albumTag as stored or as shown ("vacation_2015" or "vacation 2015"). The list
    // reloads, then albumRenamed() gives the new tag as the server wrote it; renameFailed() says why not, e.g. a tag
    // that is taken.
    Q_INVOKABLE void renameAlbum(const QString& albumTag, const QString& newTag);
    bool isRenaming() const;
    // The same album: "_" and " " are the same, as is any case.
    static bool isSameAlbum(const QString& albumTag, const QString& otherTag);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void sortChanged();
    void filterTextChanged();
    void loadingChanged();
    void errorMessageChanged();
    void countChanged();
    void renamingChanged();
    void albumRenamed(const QString& oldTag, const QString& newTag);
    void renameFailed(const QString& message);

private:
    void setAlbums(const QList<server_client::Album>& albums);
    void showAlbums();
    void setLoading(bool loading);
    void setErrorMessage(const QString& message);
    void setRenaming(bool renaming);

    connection::Connection* m_connection;
    settings::Settings* m_settings;
    QList<server_client::Album> m_albums;
    QList<server_client::Album> m_shown;
    Sort m_sort = Sort::RecentlyChanged;
    QString m_filterText;
    bool m_loading = false;
    QString m_errorMessage;
    int m_loadNumber = 0;  // answers to an older load are ignored
    bool m_renaming = false;
};

}  // namespace photobook::library
