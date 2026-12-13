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
// videos, narrowed by their rules) and the Albums tab. The Albums tab is always there, and at least one media tab.
// Each change is saved at once. At the first start they are Library and Albums, the one used last current.
class LibraryTabs : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY currentChanged)
    Q_PROPERTY(Kind currentKind READ currentKind NOTIFY currentChanged)
    Q_PROPERTY(QString currentName READ currentName NOTIFY currentChanged)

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
        // A media tab's filter, in the search syntax, e.g. "character:* -rating:private"; empty: everything. An
        // Albums tab has none.
        QString query;
        bool operator==(const Tab&) const = default;
    };

    enum Role
    {
        NameRole = Qt::UserRole + 1,
        KindRole,
        QueryRole,
    };

    explicit LibraryTabs(settings::Settings* settings, QObject* parent = nullptr);

    int count() const;
    const Tab& at(int row) const;  // row from 0 to count() - 1

    int current() const;
    void setCurrent(int row);  // a row that is not there is ignored
    Kind currentKind() const;
    QString currentName() const;
    // The current tab if it is a media tab, else the first one: where a search for a tag goes
    Q_INVOKABLE void showMedia();

    // Refused (false): an empty name, a second Albums tab, another kind for a tab, a row that is not there, removing
    // the Albums tab or the last media tab. An Albums tab has no rules.
    bool add(const Tab& tab);  // at the end
    bool update(int row, const Tab& tab);
    Q_INVOKABLE bool move(int from, int to);
    Q_INVOKABLE bool remove(int row);

    // For the settings: {"name", "kind", "query"}; empty for a row that is not there
    Q_INVOKABLE QVariantMap tabAt(int row) const;
    // The new tab's row, or -1 if refused, e.g. for an empty name
    Q_INVOKABLE int addMediaTab(const QString& name, const QString& query);
    // The tab keeps its kind; an Albums tab ignores the query.
    Q_INVOKABLE bool updateTab(int row, const QString& name, const QString& query);
    Q_INVOKABLE bool isRemovable(int row) const;  // not the Albums tab nor the last media tab

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void countChanged();
    void currentChanged();  // also when the current tab itself changes

private:
    std::optional<Tab> tidied(Tab tab, int replacing = -1) const;
    void save();
    void saveCurrent();

    settings::Settings* m_settings;
    QList<Tab> m_tabs;
    int m_current = 0;
};

}  // namespace photobook::library
