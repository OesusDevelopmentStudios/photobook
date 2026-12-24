/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QAbstractListModel>
#include <QList>
#include <QSet>

#include "ApiTypes.hpp"
#include "Connection.hpp"
#include "Settings.hpp"

namespace photobook::library
{

// One per album with an item the user may see, as the server searches and sorts them inside the current album tab.
// Loads at login, on reload() and for each new search, sort or tab filter; empties at logout. The tab keeps the sort.
class Albums : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(Sort sort READ sort WRITE setSort NOTIFY sortChanged)
    Q_PROPERTY(Grouping grouping READ grouping WRITE setGrouping NOTIFY groupingChanged)
    Q_PROPERTY(Grouping shownGrouping READ shownGrouping NOTIFY groupingChanged)
    Q_PROPERTY(QString searchText READ searchText NOTIFY searchTextChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool selecting READ isSelecting NOTIFY selectingChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)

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
        GroupRole,  // the heading of its group, e.g. "2015" or "comic"; empty when not grouped
        SelectedRole,
    };

    Albums(connection::Connection* connection, settings::Settings* settings, QObject* parent = nullptr);

    // As the tabs keep a sort: a word such as "newest_first". An unknown word or none is the first sort; "size", from
    // before there were more, is the largest first.
    static Sort sortFromWord(const QString& word);
    static QString wordOf(Sort sort);

    // Year: of each album's oldest item, for Newest and Oldest first only. Category: under every sort, the categories
    // A to Z, albums without one last, in the sort within each.
    enum class Grouping
    {
        None,
        Year,
        Category,
    };
    Q_ENUM(Grouping)

    // As the tabs keep a group: "year" or "category"; empty for none, and an unknown word is none.
    static Grouping groupingFromWord(const QString& word);
    static QString wordOf(Grouping grouping);

    Q_INVOKABLE void reload();

    Sort sort() const;
    void setSort(Sort sort);
    // The one chosen, which the tab keeps, and the one shown: no years under a sort by something else
    Grouping grouping() const;
    void setGrouping(Grouping grouping);
    Grouping shownGrouping() const;
    // In the search syntax over the album tags; a word without namespace also finds part of a name or tag. Empty: all.
    QString searchText() const;
    Q_INVOKABLE void search(const QString& text);
    // The current album tab: its filter, searched together with the text (empty: none); the text searched in it; its
    // sort. Loads once if any of them changes.
    void showTab(const QString& query, const QString& text, Sort sort);

    bool isLoading() const;
    QString errorMessage() const;
    int count() const;
    std::optional<server_client::Album> albumAt(int row) const;  // nothing for a row that is not there
    // Those of them that are shown, e.g. after their tags changed on the server; they stay, also if the search would no
    // longer find them.
    void replaceAlbums(const QList<server_client::Album>& albums);

    // Selecting albums for changing them at once, as in Library: there is a selection only while selecting. It is kept
    // by tag through reloads, sorts and groups, as long as the album is there; a new search or tab empties it and goes
    // on selecting. Logging out ends it.
    Q_INVOKABLE void startSelecting();
    Q_INVOKABLE void stopSelecting();
    bool isSelecting() const;
    Q_INVOKABLE void toggleSelected(int row);  // also where a range starts
    // Shift+click: from where the last range started to this row
    Q_INVOKABLE void selectRange(int row, bool addToSelection);
    Q_INVOKABLE void clearSelection();
    QList<server_client::Album> selectedAlbums() const;  // in the order shown
    int selectedCount() const;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void sortChanged();
    void groupingChanged();  // also of the shown one
    void searchTextChanged();
    void loadingChanged();
    void errorMessageChanged();
    void countChanged();
    void selectionChanged();  // also when a selected album changed
    void selectingChanged();

private:
    void setAlbums(const QList<server_client::Album>& albums);
    QList<server_client::Album> arranged(QList<server_client::Album> albums) const;
    void arrangeAgain();
    void showAlbums(const QList<server_client::Album>& albums);
    int rowOf(const QString& tag) const;  // -1 if it is not shown
    void setSelection(const QSet<QString>& tags);
    void setSelecting(bool selecting);
    void followShownGrouping(Grouping shownBefore);
    QString groupOf(const server_client::Album& album) const;
    void setLoading(bool loading);
    void setErrorMessage(const QString& message);

    connection::Connection* m_connection;
    QList<server_client::Album> m_received;  // in the server's order
    QList<server_client::Album> m_albums;    // as shown, in their groups
    Sort m_sort = Sort::RecentlyChanged;
    Grouping m_grouping = Grouping::None;
    QString m_searchText;
    QString m_tabQuery;
    QSet<QString> m_selectedTags;
    QString m_rangeStartTag;  // empty: no range started
    bool m_selecting = false;
    bool m_loading = false;
    QString m_errorMessage;
    int m_loadNumber = 0;  // answers to an older load are ignored
};

}  // namespace photobook::library
