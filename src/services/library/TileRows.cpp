/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "TileRows.hpp"

#include <algorithm>

namespace photobook::library
{

TileRows::TileRows(QObject* parent)
    : QAbstractTableModel(parent)
{}

QAbstractItemModel* TileRows::sourceModel() const
{
    return m_source;
}

void TileRows::setSourceModel(QAbstractItemModel* model)
{
    if (model == m_source)
    {
        return;
    }

    if (m_source != nullptr)
    {
        disconnect(m_source, nullptr, this, nullptr);
    }

    m_source = model;
    if (m_source != nullptr)
    {
        connect(m_source, &QAbstractItemModel::modelReset, this, &TileRows::reset);
        connect(m_source, &QAbstractItemModel::layoutChanged, this, &TileRows::reset);
        connect(m_source, &QAbstractItemModel::rowsMoved, this, &TileRows::reset);
        connect(m_source, &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex&, int first, int) {
            layOutAgain(first);
        });
        connect(m_source, &QAbstractItemModel::rowsRemoved, this, [this](const QModelIndex&, int first, int) {
            layOutAgain(first);
        });
        connect(m_source, &QAbstractItemModel::dataChanged, this, &TileRows::forwardDataChange);
        connect(m_source, &QObject::destroyed, this, &TileRows::reset);
    }

    reset();
    Q_EMIT sourceModelChanged();
}

int TileRows::columns() const
{
    return m_columns;
}

void TileRows::setColumns(int columns)
{
    columns = std::max(columns, 1);
    if (columns == m_columns)
    {
        return;
    }

    m_columns = columns;
    reset();
    Q_EMIT columnsChanged();
}

int TileRows::sourceRowAt(int row, int column) const
{
    if (row < 0 || row >= m_rows.size() || column < 0 || column >= m_rows.at(row).count)
    {
        return -1;
    }

    return m_rows.at(row).first + column;
}

QPoint TileRows::cellOf(int sourceRow) const
{
    const int row = m_rowOfSource.value(sourceRow, -1);
    return row < 0 ? QPoint(-1, -1) : QPoint(sourceRow - m_rows.at(row).first, row);
}

bool TileRows::isHeading(int row) const
{
    return row >= 0 && row < m_rows.size() && m_rows.at(row).isHeading;
}

QString TileRows::headingAt(int row) const
{
    return row >= 0 && row < m_rows.size() ? m_rows.at(row).heading : QString();
}

int TileRows::headingsBefore(int row) const
{
    return static_cast<int>(std::ranges::lower_bound(m_headingRows, row) - m_headingRows.begin());
}

int TileRows::nextHeading(int row) const
{
    const auto next = std::ranges::upper_bound(m_headingRows, row);
    return next != m_headingRows.end() ? *next : -1;
}

int TileRows::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

// Children have no rows: their columns do not matter.
int TileRows::columnCount(const QModelIndex&) const
{
    return m_columns;
}

// The kind as a number: QML's DelegateChooser compares it with the enum's values.
QVariant TileRows::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
    {
        return {};
    }

    const Row& row = m_rows.at(index.row());
    const int column = index.column();
    if (row.isHeading)
    {
        switch (role)
        {
        case CellKindRole:
            return static_cast<int>(column == 0 ? CellKind::Heading : CellKind::Empty);
        case HeadingRole:
            return column == 0 ? row.heading : QString();
        case SourceRowRole:
            return -1;
        default:
            return {};
        }
    }

    if (column >= row.count)
    {
        switch (role)
        {
        case CellKindRole:
            return static_cast<int>(CellKind::Empty);
        case SourceRowRole:
            return -1;
        default:
            return {};
        }
    }

    const int sourceRow = row.first + column;
    switch (role)
    {
    case CellKindRole:
        return static_cast<int>(CellKind::Tile);
    case SourceRowRole:
        return sourceRow;
    default:
        return m_source->index(sourceRow, 0).data(role);
    }
}

QHash<int, QByteArray> TileRows::roleNames() const
{
    QHash<int, QByteArray> names = m_source != nullptr ? m_source->roleNames() : QHash<int, QByteArray>();
    names.insert(CellKindRole, "cellKind");
    names.insert(SourceRowRole, "sourceRow");
    names.insert(HeadingRole, "heading");
    return names;
}

QList<TileRows::Row> TileRows::laidOut() const
{
    QList<Row> rows;
    const int count = m_source != nullptr ? m_source->rowCount() : 0;
    QStringList groups;
    groups.reserve(count);
    for (int sourceRow = 0; sourceRow < count; ++sourceRow)
    {
        groups.append(groupOf(sourceRow));
    }

    for (int start = 0; start < count;)
    {
        const QString& heading = groups.at(start);
        const int end = static_cast<int>(std::find_if(groups.cbegin() + start,
                                                      groups.cend(),
                                                      [&heading](const QString& group) { return group != heading; }) -
                                         groups.cbegin());
        if (!heading.isEmpty())
        {
            rows.append({.isHeading = true, .first = start, .count = 0, .heading = heading});
        }

        for (int first = start; first < end; first += m_columns)
        {
            rows.append(
                {.isHeading = false, .first = first, .count = std::min(m_columns, end - first), .heading = heading});
        }

        start = end;
    }

    return rows;
}

void TileRows::updateRowOfSource()
{
    m_rowOfSource.fill(-1, m_source != nullptr ? m_source->rowCount() : 0);
    m_headingRows.clear();
    for (int row = 0; row < m_rows.size(); ++row)
    {
        const Row& tiles = m_rows.at(row);
        if (tiles.isHeading)
        {
            m_headingRows.append(row);
        }

        for (int column = 0; column < tiles.count; ++column)
        {
            m_rowOfSource[tiles.first + column] = row;
        }
    }
}

// A row of tiles stays only if it ends before the first source row that changed: past it, the same numbers may stand
// for other items.
void TileRows::layOutAgain(int firstChangedSourceRow)
{
    findGroupRole();  // a source may have its roles only from its first row on, as QML's ListModel
    const QList<Row> rows = laidOut();
    qsizetype kept = 0;
    while (kept < rows.size() && kept < m_rows.size() && rows.at(kept) == m_rows.at(kept) &&
           rows.at(kept).first + rows.at(kept).count <= firstChangedSourceRow)
    {
        ++kept;
    }

    if (kept < m_rows.size())
    {
        beginRemoveRows({}, static_cast<int>(kept), static_cast<int>(m_rows.size() - 1));
        m_rows.resize(kept);
        updateRowOfSource();
        endRemoveRows();
    }

    if (kept < rows.size())
    {
        beginInsertRows({}, static_cast<int>(kept), static_cast<int>(rows.size() - 1));
        m_rows = rows;
        updateRowOfSource();
        endInsertRows();
    }
}

void TileRows::reset()
{
    beginResetModel();
    findGroupRole();
    m_rows = laidOut();
    updateRowOfSource();
    endResetModel();
}

void TileRows::forwardDataChange(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QList<int>& roles)
{
    if (roles.isEmpty() || roles.contains(m_groupRole))
    {
        layOutAgain(topLeft.row());
    }

    Q_EMIT dataChanged(
        index(m_rowOfSource.at(topLeft.row()), 0), index(m_rowOfSource.at(bottomRight.row()), m_columns - 1), roles);
}

void TileRows::findGroupRole()
{
    m_groupRole = m_source != nullptr ? m_source->roleNames().key("group", -1) : -1;
}

QString TileRows::groupOf(int sourceRow) const
{
    return m_groupRole < 0 ? QString() : m_source->index(sourceRow, 0).data(m_groupRole).toString();
}

}  // namespace photobook::library
