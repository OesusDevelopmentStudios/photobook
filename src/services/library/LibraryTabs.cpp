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
    return {stored.name, kind, stored.query, stored.sort, stored.group};
}

Stored toStored(const LibraryTabs::Tab& tab)
{
    return {tab.name, tab.kind == LibraryTabs::Kind::Albums ? albumsWord : mediaWord, tab.query, tab.sort, tab.group};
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
        // As stored, tidied: a file edited by hand may have a nameless tab. The Albums tab's sort from before each tab
        // had its own goes to the album tabs.
        const QString oldAlbumSort = m_settings->albumSort().value_or(QString());
        for (const Stored& entry : *stored)
        {
            Tab tab = fromStored(entry);
            if (tab.name.trimmed().isEmpty())
            {
                tab.name = defaultName(tab.kind);
            }

            if (tab.kind == Kind::Albums && tab.sort.isEmpty())
            {
                tab.sort = oldAlbumSort;
            }

            if (const std::optional<Tab> kept = tidied(tab))
            {
                m_tabs.append(*kept);
            }
        }

        // At least one tab of each kind
        if (!std::ranges::contains(m_tabs, Kind::Media, &Tab::kind))
        {
            m_tabs.prepend(libraryTab());
        }

        if (!std::ranges::contains(m_tabs, Kind::Albums, &Tab::kind))
        {
            m_tabs.append(albumsTab());
        }

        m_current = std::clamp(m_settings->currentLibraryTab().value_or(0), 0, static_cast<int>(m_tabs.size()) - 1);
        if (!oldAlbumSort.isEmpty())
        {
            save();
            m_settings->removeAlbumSort();
        }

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

// Not a change of the current tab: what it shows was sorted that way already.
void LibraryTabs::setCurrentSort(const QString& sort)
{
    if (sort == m_tabs.at(m_current).sort)
    {
        return;
    }

    m_tabs[m_current].sort = sort;
    Q_EMIT dataChanged(index(m_current), index(m_current));
    save();
}

// Likewise: grouped that way already
void LibraryTabs::setCurrentGroup(const QString& group)
{
    if (group == m_tabs.at(m_current).group)
    {
        return;
    }

    m_tabs[m_current].group = group;
    Q_EMIT dataChanged(index(m_current), index(m_current));
    save();
}

void LibraryTabs::showMedia()
{
    showKind(Kind::Media);
}

void LibraryTabs::showAlbums()
{
    showKind(Kind::Albums);
}

void LibraryTabs::showKind(Kind kind)
{
    if (currentKind() != kind)
    {
        setCurrent(static_cast<int>(std::ranges::find(m_tabs, kind, &Tab::kind) - m_tabs.begin()));
    }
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
    if (row < 0 || row >= count() || (tab.kind != m_tabs.at(row).kind && isLastOfItsKind(row)))
    {
        return false;
    }

    std::optional<Tab> updated = tidied(tab);
    if (!updated.has_value())
    {
        return false;
    }

    if (updated->kind != m_tabs.at(row).kind)
    {
        updated->sort.clear();
        updated->group.clear();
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
    return row >= 0 && row < count() &&
           update(row, {name, m_tabs.at(row).kind, query, m_tabs.at(row).sort, m_tabs.at(row).group});
}

bool LibraryTabs::setKind(int row, Kind kind)
{
    if (row < 0 || row >= count())
    {
        return false;
    }

    Tab tab = m_tabs.at(row);
    tab.kind = kind;
    return update(row, tab);
}

bool LibraryTabs::isRemovable(int row) const
{
    return row >= 0 && row < count() && !isLastOfItsKind(row);
}

bool LibraryTabs::mayChangeKind(int row) const
{
    return isRemovable(row);
}

bool LibraryTabs::isLastOfItsKind(int row) const
{
    return std::ranges::count(m_tabs, m_tabs.at(row).kind, &Tab::kind) == 1;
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
    case IconRole:
        return tab.kind == Kind::Albums ? QStringLiteral("folder-symbolic") : QStringLiteral("folder-pictures");
    default:
        return {};
    }
}

QHash<int, QByteArray> LibraryTabs::roleNames() const
{
    return {{NameRole, "name"}, {KindRole, "kind"}, {QueryRole, "query"}, {IconRole, "iconName"}};
}

// The tab as kept, or nothing if it is refused: a name trimmed and not empty, a query trimmed
std::optional<LibraryTabs::Tab> LibraryTabs::tidied(Tab tab) const
{
    tab.name = tab.name.trimmed();
    if (tab.name.isEmpty())
    {
        return std::nullopt;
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
