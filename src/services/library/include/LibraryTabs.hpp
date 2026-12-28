/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QStringList>
#include <QVariantMap>

#include "Settings.hpp"

namespace photobook::library
{

// The library page's tabs, kept in this computer's settings, not on the server: media tabs (a grid of photos and
// videos) and album tabs, each narrowed by its filter and with its own sort. There is always at least one of each
// kind. Each change is saved at once. At the first start they are Library and Albums, the one used last current.
class LibraryTabs : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY currentChanged)
    Q_PROPERTY(Kind currentKind READ currentKind NOTIFY currentChanged)
    Q_PROPERTY(QString currentName READ currentName NOTIFY currentChanged)
    Q_PROPERTY(int movingRow READ movingRow NOTIFY movingChanged)  // the tab being dragged; -1 when none

public:
    enum class Kind
    {
        Media,
        Albums,
    };
    Q_ENUM(Kind)

    struct Tab
    {
        QString name;
        Kind kind = Kind::Media;
        // In the search syntax, over the media's tags or the albums' own, e.g. "character:* -rating:private";
        // empty: everything
        QString query;
        // As Library and Albums write their sorts, e.g. "newest_first"; empty: none chosen, the kind's first
        QString sort = {};
        // Likewise their groups, e.g. "year"; empty: none
        QString group = {};
        bool operator==(const Tab&) const = default;
    };

    enum Role
    {
        NameRole = Qt::UserRole + 1,
        KindRole,
        QueryRole,
        IconRole = Qt::DecorationRole,  // its kind's icon's name, e.g. "folder-symbolic"
    };

    explicit LibraryTabs(settings::Settings* settings, QObject* parent = nullptr);

    int count() const;
    const Tab& at(int row) const;  // row from 0 to count() - 1

    int current() const;
    void setCurrent(int row);  // a row that is not there is ignored
    Kind currentKind() const;
    QString currentName() const;
    // The current tab's sort and group, as chosen in the library's sidebar; the tab keeps them.
    void setCurrentSort(const QString& sort);
    void setCurrentGroup(const QString& group);
    // The current tab if it is a media tab, else the first one: where a search for a tag goes
    Q_INVOKABLE void showMedia();
    // Likewise for albums: where a search for an album's tag goes
    Q_INVOKABLE void showAlbums();

    // Refused (false): an empty name, a row that is not there, removing the last tab of a kind or giving it another
    // kind. Another kind drops the tab's sort and group: those of one kind mean nothing to the other.
    bool add(const Tab& tab);  // at the end
    bool update(int row, const Tab& tab);

    // Dragging a tab: the others make room as it goes; the order is saved once it is dropped, and cancelling puts it
    // back where it was.
    Q_INVOKABLE bool startMove(int row);
    Q_INVOKABLE void previewMove(int toRow);  // the dragged tab's place now
    Q_INVOKABLE void finishMove();
    Q_INVOKABLE void cancelMove();
    int movingRow() const;
    Q_INVOKABLE bool remove(int row);

    // For the settings: {"name", "kind", "query"}; empty for a row that is not there
    Q_INVOKABLE QVariantMap tabAt(int row) const;
    // The new tab's row, or -1 if refused, e.g. for an empty name
    Q_INVOKABLE int addMediaTab(const QString& name, const QString& query);
    Q_INVOKABLE bool updateTab(int row, const QString& name, const QString& query);  // keeps its kind, sort, group
    Q_INVOKABLE bool setKind(int row, Kind kind);
    Q_INVOKABLE bool isRemovable(int row) const;    // not the last tab of its kind
    Q_INVOKABLE bool mayChangeKind(int row) const;  // likewise

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void countChanged();
    void currentChanged();  // also when the current tab itself changes
    void movingChanged();

private:
    void showKind(Kind kind);  // the current tab if it is of that kind, else the first one that is
    std::optional<Tab> tidied(Tab tab) const;
    bool isLastOfItsKind(int row) const;
    void moveRow(int from, int to);
    void save();
    void saveCurrent();

    settings::Settings* m_settings;
    QList<Tab> m_tabs;
    int m_current = 0;
    int m_moveStart = -1;  // where the dragged tab was; -1 when none is
    int m_movingRow = -1;
};

}  // namespace photobook::library
