/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QAbstractTableModel>
#include <QList>
#include <QPoint>
#include <QPointer>
#include <QString>

namespace photobook::library
{

// The rows of a grid of tiles over a list model, for a table view: a group starts where the source's "group" role
// changes, on a row of its own with its heading in the first cell (none for an empty group), then rows of as many tiles
// as there are columns. Cells past a group's last tile are empty. Tile cells give the source's roles.
class TileRows : public QAbstractTableModel
{
    Q_OBJECT

    Q_PROPERTY(QAbstractItemModel* sourceModel READ sourceModel WRITE setSourceModel NOTIFY sourceModelChanged)
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged)

public:
    enum class CellKind
    {
        Tile,
        Heading,
        Empty,
    };
    Q_ENUM(CellKind)

    // Far above the source's own roles
    enum Role
    {
        CellKindRole = Qt::UserRole + 1000,
        SourceRowRole,  // of a tile; -1 for other cells
        HeadingRole,    // of a heading cell
    };

    explicit TileRows(QObject* parent = nullptr);

    QAbstractItemModel* sourceModel() const;
    void setSourceModel(QAbstractItemModel* model);
    int columns() const;
    void setColumns(int columns);  // at least 1

    Q_INVOKABLE int sourceRowAt(int row, int column) const;  // -1 for a cell without a tile
    // The tile's cell (x the column, y the row); (-1, -1) for a source row that is not there
    Q_INVOKABLE QPoint cellOf(int sourceRow) const;
    Q_INVOKABLE bool isHeading(int row) const;
    // The heading of the group the row is in; empty for a group without one or a row that is not there
    Q_INVOKABLE QString headingAt(int row) const;
    // For a row's place, as heading rows have another height: the heading rows above it
    Q_INVOKABLE int headingsBefore(int row) const;
    Q_INVOKABLE int nextHeading(int row) const;  // the first heading row below it; -1 for none

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void sourceModelChanged();
    void columnsChanged();

private:
    // A heading row, or a row of count tiles from first on
    struct Row
    {
        bool isHeading = false;
        int first = 0;
        int count = 0;
        QString heading = {};  // of the group the row is in
        bool operator==(const Row&) const = default;
    };

    QList<Row> laidOut() const;
    // After the source changed from this row on: the rows that differ go, and come again as they are now
    void layOutAgain(int firstChangedSourceRow);
    void updateRowOfSource();
    void reset();
    void forwardDataChange(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QList<int>& roles);
    void findGroupRole();
    QString groupOf(int sourceRow) const;

    QPointer<QAbstractItemModel> m_source;
    int m_columns = 1;
    int m_groupRole = -1;  // -1: the source has no "group" role
    QList<Row> m_rows;
    QList<int> m_rowOfSource;  // the row of each source row's tile
    QList<int> m_headingRows;  // in order
};

}  // namespace photobook::library
