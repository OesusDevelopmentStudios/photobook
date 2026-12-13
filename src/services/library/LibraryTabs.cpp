/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "LibraryTabs.hpp"

#include <algorithm>

#include <KLocalizedString>

namespace
{

using photobook::library::LibraryTabs;
using Stored = photobook::settings::Settings::LibraryTab;

// As stored in the settings: words, so the config file stays readable
const QString mediaWord = QStringLiteral("media");
const QString albumsWord = QStringLiteral("albums");

QString defaultName(LibraryTabs::Kind kind)
{
    return kind == LibraryTabs::Kind::Albums ? i18nc("@title:tab", "Albums") : i18nc("@title:tab", "Library");
}

LibraryTabs::Tab libraryTab()
{
    return {defaultName(LibraryTabs::Kind::Media), LibraryTabs::Kind::Media, {}};
}

LibraryTabs::Tab albumsTab()
{
    return {defaultName(LibraryTabs::Kind::Albums), LibraryTabs::Kind::Albums, {}};
}

LibraryTabs::Tab fromStored(const Stored& stored)
{
    const LibraryTabs::Kind kind = stored.kind == albumsWord ? LibraryTabs::Kind::Albums : LibraryTabs::Kind::Media;
    return {stored.name, kind, stored.query};
}

Stored toStored(const LibraryTabs::Tab& tab)
{
    return {tab.name, tab.kind == LibraryTabs::Kind::Albums ? albumsWord : mediaWord, tab.query};
}

}  // namespace

namespace photobook::library
{

LibraryTabs::LibraryTabs(settings::Settings* settings, QObject* parent)
    : QAbstractListModel(parent)
    , m_settings(settings)
{
    const std::optional<QList<Stored>> stored = m_settings->libraryTabs();
    if (stored.has_value())
    {
        // As stored, tidied: a file edited by hand may have a nameless tab or a second Albums tab.
        for (const Stored& entry : *stored)
        {
            Tab tab = fromStored(entry);
            if (tab.name.trimmed().isEmpty())
            {
                tab.name = defaultName(tab.kind);
            }

            if (const std::optional<Tab> kept = tidied(tab))
            {
                m_tabs.append(*kept);
            }
        }

        // Albums always, and at least one media tab
        if (!std::ranges::contains(m_tabs, Kind::Media, &Tab::kind))
        {
            m_tabs.prepend(libraryTab());
        }

        if (!std::ranges::contains(m_tabs, Kind::Albums, &Tab::kind))
        {
            m_tabs.append(albumsTab());
        }

        m_current = std::clamp(m_settings->currentLibraryTab().value_or(0), 0, static_cast<int>(m_tabs.size()) - 1);
        return;
    }

    // The first start: both tabs, also one the old switches hid, the one used last current
    m_tabs = {libraryTab(), albumsTab()};
    m_current = m_settings->oldLibraryTab() == albumsWord ? 1 : 0;
    save();
    saveCurrent();
    m_settings->removeOldLibraryTabSwitches();
}

int LibraryTabs::count() const
{
    return static_cast<int>(m_tabs.size());
}

const LibraryTabs::Tab& LibraryTabs::at(int row) const
{
    return m_tabs.at(row);
}

int LibraryTabs::current() const
{
    return m_current;
}

void LibraryTabs::setCurrent(int row)
{
    if (row == m_current || row < 0 || row >= count())
    {
        return;
    }

    m_current = row;
    saveCurrent();
    Q_EMIT currentChanged();
}

LibraryTabs::Kind LibraryTabs::currentKind() const
{
    return m_tabs.at(m_current).kind;
}

QString LibraryTabs::currentName() const
{
    return m_tabs.at(m_current).name;
}

void LibraryTabs::showMedia()
{
    if (currentKind() == Kind::Media)
    {
        return;
    }

    setCurrent(static_cast<int>(std::ranges::find(m_tabs, Kind::Media, &Tab::kind) - m_tabs.begin()));
}

bool LibraryTabs::add(const Tab& tab)
{
    const std::optional<Tab> added = tidied(tab);
    if (!added.has_value())
    {
        return false;
    }

    beginInsertRows({}, count(), count());
    m_tabs.append(*added);
    endInsertRows();
    save();
    Q_EMIT countChanged();
    return true;
}

bool LibraryTabs::update(int row, const Tab& tab)
{
    if (row < 0 || row >= count() || tab.kind != m_tabs.at(row).kind)
    {
        return false;
    }

    const std::optional<Tab> updated = tidied(tab, row);
    if (!updated.has_value())
    {
        return false;
    }

    if (*updated == m_tabs.at(row))
    {
        return true;
    }

    m_tabs[row] = *updated;
    Q_EMIT dataChanged(index(row), index(row));
    save();

    if (row == m_current)
    {
        Q_EMIT currentChanged();
    }

    return true;
}

bool LibraryTabs::move(int from, int to)
{
    if (m_moveStart >= 0 || from < 0 || from >= count() || to < 0 || to >= count() || from == to)
    {
        return false;
    }

    const int currentBefore = m_current;
    moveRow(from, to);
    save();
    if (m_current != currentBefore)
    {
        saveCurrent();
    }

    return true;
}

int LibraryTabs::movingRow() const
{
    return m_movingRow;
}

bool LibraryTabs::startMove(int row)
{
    if (m_moveStart >= 0 || row < 0 || row >= count())
    {
        return false;
    }

    m_moveStart = row;
    m_movingRow = row;
    Q_EMIT movingChanged();
    return true;
}

void LibraryTabs::previewMove(int toRow)
{
    if (m_movingRow < 0 || toRow < 0 || toRow >= count() || toRow == m_movingRow)
    {
        return;
    }

    moveRow(m_movingRow, toRow);
    m_movingRow = toRow;
    Q_EMIT movingChanged();
}

void LibraryTabs::finishMove()
{
    if (m_moveStart < 0)
    {
        return;
    }

    if (m_movingRow != m_moveStart)
    {
        save();
        saveCurrent();
    }

    m_moveStart = -1;
    m_movingRow = -1;
    Q_EMIT movingChanged();
}

void LibraryTabs::cancelMove()
{
    if (m_moveStart < 0)
    {
        return;
    }

    previewMove(m_moveStart);
    m_moveStart = -1;
    m_movingRow = -1;
    Q_EMIT movingChanged();
}

// The rows only, not saved; the current tab stays current, its row may change.
void LibraryTabs::moveRow(int from, int to)
{
    // Qt's destination is the row the moved one goes before, in the list as it was
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_tabs.move(from, to);
    endMoveRows();
    const int currentBefore = m_current;
    if (m_current == from)
    {
        m_current = to;
    }
    else if (from < m_current && m_current <= to)
    {
        --m_current;
    }
    else if (to <= m_current && m_current < from)
    {
        ++m_current;
    }

    if (m_current != currentBefore)
    {
        Q_EMIT currentChanged();
    }
}

bool LibraryTabs::remove(int row)
{
    if (!isRemovable(row))
    {
        return false;
    }

    const int currentBefore = m_current;
    beginRemoveRows({}, row, row);
    m_tabs.removeAt(row);
    endRemoveRows();
    save();
    // The current tab stays current; if it went, the one now in its place, or the last
    if (row < m_current || m_current == count())
    {
        --m_current;
    }

    saveCurrent();
    if (row == currentBefore || m_current != currentBefore)
    {
        Q_EMIT currentChanged();
    }

    Q_EMIT countChanged();
    return true;
}

QVariantMap LibraryTabs::tabAt(int row) const
{
    if (row < 0 || row >= count())
    {
        return {};
    }

    const Tab& tab = m_tabs.at(row);
    return {
        {QStringLiteral("name"), tab.name},
        {QStringLiteral("kind"), QVariant::fromValue(tab.kind)},
        {QStringLiteral("query"), tab.query},
    };
}

int LibraryTabs::addMediaTab(const QString& name, const QString& query)
{
    return add({name, Kind::Media, query}) ? count() - 1 : -1;
}

bool LibraryTabs::updateTab(int row, const QString& name, const QString& query)
{
    return row >= 0 && row < count() && update(row, {name, m_tabs.at(row).kind, query});
}

bool LibraryTabs::isRemovable(int row) const
{
    return row >= 0 && row < count() && m_tabs.at(row).kind == Kind::Media &&
           std::ranges::count(m_tabs, Kind::Media, &Tab::kind) > 1;
}

int LibraryTabs::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant LibraryTabs::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
    {
        return {};
    }

    const Tab& tab = m_tabs.at(index.row());
    switch (role)
    {
    case NameRole:
    case Qt::DisplayRole:
        return tab.name;
    case KindRole:
        return QVariant::fromValue(tab.kind);
    case QueryRole:
        return tab.query;
    default:
        return {};
    }
}

QHash<int, QByteArray> LibraryTabs::roleNames() const
{
    return {{NameRole, "name"}, {KindRole, "kind"}, {QueryRole, "query"}};
}

// The tab as kept, or nothing if it is refused: a name trimmed and not empty, no second Albums tab, an Albums tab
// without a query, a query trimmed
std::optional<LibraryTabs::Tab> LibraryTabs::tidied(Tab tab, int replacing) const
{
    tab.name = tab.name.trimmed();
    if (tab.name.isEmpty())
    {
        return std::nullopt;
    }

    if (tab.kind == Kind::Albums)
    {
        for (int row = 0; row < count(); ++row)
        {
            if (row != replacing && m_tabs.at(row).kind == Kind::Albums)
            {
                return std::nullopt;
            }
        }

        tab.query.clear();
    }

    tab.query = tab.query.trimmed();
    return tab;
}

void LibraryTabs::save()
{
    QList<Stored> stored;
    for (const Tab& tab : m_tabs)
    {
        stored.append(toStored(tab));
    }

    m_settings->setLibraryTabs(stored);
}

void LibraryTabs::saveCurrent()
{
    m_settings->setCurrentLibraryTab(m_current);
}

}  // namespace photobook::library
