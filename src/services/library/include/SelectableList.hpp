/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QAbstractListModel>
#include <QSet>
#include <QString>

namespace photobook::library
{

// Selecting items of a grid for changing them at once. There is a selection only while selecting: selecting an item
// starts it, stopping empties the selection. Both the selection and the start of a range are kept by the items' keys,
// so they stay while rows come, go and move.
class SelectableList : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(bool selecting READ isSelecting NOTIFY selectingChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)

public:
    Q_INVOKABLE void startSelecting();
    Q_INVOKABLE void stopSelecting();
    bool isSelecting() const;
    Q_INVOKABLE void toggleSelected(int row);  // also where a range starts
    // Shift+click: from where the last range started to this row
    Q_INVOKABLE void selectRange(int row, bool addToSelection);
    Q_INVOKABLE void clearSelection();
    int selectedCount() const;

    int rowCount(const QModelIndex& parent = {}) const override;

Q_SIGNALS:
    void selectingChanged();
    void selectionChanged();  // also when a selected item changed

protected:
    // selectedRole: the model's role for whether an item is selected
    SelectableList(int selectedRole, QObject* parent);

    virtual int itemCount() const = 0;
    virtual QString keyAt(int row) const = 0;  // the same as long as the item is there

    bool isRowSelected(int row) const;
    // For items that go: selectionChanged() is left to the caller, for when its rows are right again. True if one of
    // them was selected.
    bool dropFromSelection(const QSet<QString>& keys);
    // For when all items go, with the start of a range. True if there was a selection.
    bool forgetSelection();
    QSet<QString> selectedKeys() const;

private:
    void setSelection(const QSet<QString>& keys);
    void setSelecting(bool selecting);

    int m_selectedRole;
    QSet<QString> m_selectedKeys;
    QString m_rangeStartKey;  // empty: no range started
    bool m_selecting = false;
};

}  // namespace photobook::library
