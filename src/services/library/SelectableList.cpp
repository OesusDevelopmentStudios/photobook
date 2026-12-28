/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "SelectableList.hpp"

#include <algorithm>

namespace photobook::library
{

SelectableList::SelectableList(int selectedRole, QObject* parent)
    : QAbstractListModel(parent)
    , m_selectedRole(selectedRole)
{}

void SelectableList::startSelecting()
{
    setSelecting(true);
}

void SelectableList::stopSelecting()
{
    clearSelection();
    setSelecting(false);
}

bool SelectableList::isSelecting() const
{
    return m_selecting;
}

void SelectableList::toggleSelected(int row)
{
    if (row < 0 || row >= itemCount())
    {
        return;
    }

    const QString key = keyAt(row);
    QSet<QString> selection = m_selectedKeys;
    if (!selection.remove(key))
    {
        selection.insert(key);
    }

    m_rangeStartKey = key;
    setSelecting(true);
    setSelection(selection);
}

void SelectableList::selectRange(int row, bool addToSelection)
{
    if (row < 0 || row >= itemCount())
    {
        return;
    }

    int start = row;  // no start yet, or it is gone: this one alone
    for (int other = 0; other < itemCount() && !m_rangeStartKey.isEmpty(); ++other)
    {
        if (keyAt(other) == m_rangeStartKey)
        {
            start = other;
            break;
        }
    }

    QSet<QString> selection = addToSelection ? m_selectedKeys : QSet<QString>();
    for (int rangeRow = std::min(start, row); rangeRow <= std::max(start, row); ++rangeRow)
    {
        selection.insert(keyAt(rangeRow));
    }

    m_rangeStartKey = keyAt(start);
    setSelecting(true);
    setSelection(selection);
}

void SelectableList::clearSelection()
{
    m_rangeStartKey.clear();
    setSelection({});
}

int SelectableList::selectedCount() const
{
    return static_cast<int>(m_selectedKeys.size());
}

int SelectableList::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : itemCount();
}

bool SelectableList::isRowSelected(int row) const
{
    return !m_selectedKeys.isEmpty() && m_selectedKeys.contains(keyAt(row));
}

bool SelectableList::dropFromSelection(const QSet<QString>& keys)
{
    const bool hadSelected = m_selectedKeys.intersects(keys);
    m_selectedKeys -= keys;
    return hadSelected;
}

bool SelectableList::forgetSelection()
{
    m_rangeStartKey.clear();
    return dropFromSelection(selectedKeys());
}

QSet<QString> SelectableList::selectedKeys() const
{
    return m_selectedKeys;
}

void SelectableList::setSelection(const QSet<QString>& keys)
{
    if (keys == m_selectedKeys)
    {
        return;
    }

    const QSet<QString> changed = (keys - m_selectedKeys) + (m_selectedKeys - keys);
    m_selectedKeys = keys;
    int firstRow = -1;
    int lastRow = -1;
    for (int row = 0; row < itemCount(); ++row)
    {
        if (changed.contains(keyAt(row)))
        {
            firstRow = firstRow < 0 ? row : firstRow;
            lastRow = row;
        }
    }

    if (firstRow >= 0)
    {
        Q_EMIT dataChanged(index(firstRow), index(lastRow), {m_selectedRole});
    }

    Q_EMIT selectionChanged();
}

void SelectableList::setSelecting(bool selecting)
{
    if (selecting != m_selecting)
    {
        m_selecting = selecting;
        Q_EMIT selectingChanged();
    }
}

}  // namespace photobook::library
