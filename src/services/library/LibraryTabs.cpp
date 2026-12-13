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
    return {defaultName(LibraryTabs::Kind::Media), LibraryTabs::Kind::Media, {}, {}};
}

LibraryTabs::Tab albumsTab()
{
    return {defaultName(LibraryTabs::Kind::Albums), LibraryTabs::Kind::Albums, {}, {}};
}

LibraryTabs::Tab fromStored(const Stored& stored)
{
    const LibraryTabs::Kind kind = stored.kind == albumsWord ? LibraryTabs::Kind::Albums : LibraryTabs::Kind::Media;
    return {stored.name, kind, stored.showOnly, stored.leaveOut};
}

Stored toStored(const LibraryTabs::Tab& tab)
{
    return {tab.name, tab.kind == LibraryTabs::Kind::Albums ? albumsWord : mediaWord, tab.showOnly, tab.leaveOut};
}

QStringList withoutEmpty(const QStringList& rules)
{
    QStringList kept;
    for (const QString& rule : rules)
    {
        if (!rule.trimmed().isEmpty() && !kept.contains(rule.trimmed()))
        {
            kept.append(rule.trimmed());
        }
    }

    return kept;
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

        if (m_tabs.isEmpty())
        {
            m_tabs = {libraryTab(), albumsTab()};
        }

        m_current = std::clamp(m_settings->currentLibraryTab().value_or(0), 0, static_cast<int>(m_tabs.size()) - 1);
        return;
    }

    // The first start: the tabs the two switches showed, the one used last current
    const settings::Settings::OldLibraryTabs old = m_settings->oldLibraryTabs();
    bool libraryShown = old.libraryShown.value_or(true);
    bool albumsShown = old.albumsShown.value_or(true);
    if (!libraryShown && !albumsShown)
    {
        libraryShown = albumsShown = true;  // edited by hand: the app always showed one, and then showed both
    }

    if (libraryShown)
    {
        m_tabs.append(libraryTab());
    }

    if (albumsShown)
    {
        m_tabs.append(albumsTab());
    }

    m_current = old.current == albumsWord && albumsShown ? static_cast<int>(m_tabs.size()) - 1 : 0;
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

    const auto media = std::ranges::find(m_tabs, Kind::Media, &Tab::kind);
    if (media != m_tabs.end())
    {
        setCurrent(static_cast<int>(media - m_tabs.begin()));
    }
}

bool LibraryTabs::hasMediaTab() const
{
    return std::ranges::contains(m_tabs, Kind::Media, &Tab::kind);
}

bool LibraryTabs::hasAlbumsTab() const
{
    return std::ranges::contains(m_tabs, Kind::Albums, &Tab::kind);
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
    if (row < 0 || row >= count())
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

    const bool kindChanged = updated->kind != m_tabs.at(row).kind;
    m_tabs[row] = *updated;
    Q_EMIT dataChanged(index(row), index(row));
    save();
    if (kindChanged)
    {
        Q_EMIT countChanged();  // which kinds there are
    }

    if (row == m_current)
    {
        Q_EMIT currentChanged();
    }

    return true;
}

bool LibraryTabs::move(int from, int to)
{
    if (from < 0 || from >= count() || to < 0 || to >= count() || from == to)
    {
        return false;
    }

    // Qt's destination is the row the moved one goes before, in the list as it was
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_tabs.move(from, to);
    endMoveRows();
    save();
    // The current tab stays current: its row may have changed.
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
        saveCurrent();
        Q_EMIT currentChanged();
    }

    return true;
}

bool LibraryTabs::remove(int row)
{
    if (row < 0 || row >= count() || count() == 1)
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
    case ShowOnlyRole:
        return tab.showOnly;
    case LeaveOutRole:
        return tab.leaveOut;
    default:
        return {};
    }
}

QHash<int, QByteArray> LibraryTabs::roleNames() const
{
    return {{NameRole, "name"}, {KindRole, "kind"}, {ShowOnlyRole, "showOnly"}, {LeaveOutRole, "leaveOut"}};
}

// The tab as kept, or nothing if it is refused: a name trimmed and not empty, no second Albums tab, an Albums tab
// without rules, rules without blanks or repeats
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

        tab.showOnly.clear();
        tab.leaveOut.clear();
    }

    tab.showOnly = withoutEmpty(tab.showOnly);
    tab.leaveOut = withoutEmpty(tab.leaveOut);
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
