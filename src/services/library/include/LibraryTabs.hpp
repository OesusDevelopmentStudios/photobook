/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QStringList>

#include "Settings.hpp"

namespace photobook::library
{

// The library page's tabs, kept in this computer's settings, not on the server: media tabs (a grid of photos and
// videos, narrowed by their rules) and at most one Albums tab. At least one tab remains. Each change is saved at once.
// At the first start the tabs are made from the two switches that showed or hid the Library and Albums tabs.
class LibraryTabs : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY currentChanged)
    Q_PROPERTY(Kind currentKind READ currentKind NOTIFY currentChanged)
    Q_PROPERTY(QString currentName READ currentName NOTIFY currentChanged)
    Q_PROPERTY(bool hasMediaTab READ hasMediaTab NOTIFY countChanged)
    Q_PROPERTY(bool hasAlbumsTab READ hasAlbumsTab NOTIFY countChanged)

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
        // A media tab's rules, each a tag or a pattern such as "character:*": it shows only what has one of the first
        // (none: everything) and leaves out what has any of the second.
        QStringList showOnly;
        QStringList leaveOut;
        bool operator==(const Tab&) const = default;
    };

    enum Role
    {
        NameRole = Qt::UserRole + 1,
        KindRole,
        ShowOnlyRole,
        LeaveOutRole,
    };

    explicit LibraryTabs(settings::Settings* settings, QObject* parent = nullptr);

    int count() const;
    const Tab& at(int row) const;  // row from 0 to count() - 1

    int current() const;
    void setCurrent(int row);  // a row that is not there is ignored
    Kind currentKind() const;
    QString currentName() const;
    // The current tab if it is a media tab, else the first one, if any: where a search for a tag goes
    Q_INVOKABLE void showMedia();

    bool hasMediaTab() const;
    bool hasAlbumsTab() const;

    // Refused (false): an empty name, a second Albums tab, a row that is not there, removing the last tab. An Albums
    // tab has no rules.
    bool add(const Tab& tab);  // at the end
    bool update(int row, const Tab& tab);
    bool move(int from, int to);
    bool remove(int row);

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
