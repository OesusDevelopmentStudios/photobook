/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include "Namespaces.hpp"
#include "TagRowsEditor.hpp"
#include "hlp/TagNames.hpp"

namespace photobook::tag_editor
{

// One namespace, for a tag pane or an edit view
struct NamespaceRow
{
    QString namespaceName;
    bool dropdown = false;     // a built-in one-tag namespace: one tag, or none unless mandatory, chosen from `options`
    bool fixedValues = false;  // only `options` may be chosen, e.g. the ratings
    bool mandatory = false;    // the dropdown offers no "none", as every item has a value: the ratings
    bool keepable = false;     // the dropdown offers "keep as is" first, for many items at once
    QStringList options = {};  // for a dropdown: the names to choose from
    QString value = {};        // for a dropdown: the name after the changes, or the shared one; empty: none
    QString noneText = {};     // for a dropdown: what it calls "no value", if not "–"
    bool changed = false;      // for a dropdown: the value differs from the item's, or is not kept as is
    QVariantList tags = {};    // tagEntry() of each tag
    bool editable = true;      // false: the server alone sets its tags (meta), shown without controls

    // One more of the dropdown's options, e.g. a new value typed in; not if it is one already, or empty
    void offer(const QString& name);
    bool operator==(const NamespaceRow&) const = default;
};

// The namespaces while an item's tags are edited, one row each, for the edit view. The rows stay while their
// content changes, so a field the user is typing in keeps its focus.
class NamespaceRows : public QAbstractListModel
{
    Q_OBJECT

public:
    using Row = NamespaceRow;

    enum Role
    {
        NamespaceRole = Qt::UserRole + 1,
        DropdownRole,
        FixedValuesRole,
        MandatoryRole,
        KeepableRole,
        NoneTextRole,
        OptionsRole,
        ValueRole,
        ChangedRole,
        TagsRole,
        EditableRole,
    };

    using QAbstractListModel::QAbstractListModel;

    // Rows for the same namespaces change in place; other namespaces start over.
    void setRows(const QList<Row>& rows);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    bool hasSameNamespaces(const QList<Row>& rows) const;

    QList<Row> m_rows;
};

// The namespace's row, without tags or a value yet; a dropdown offers the allowed values, or else those in use.
NamespaceRows::Row rowFor(const Namespaces::Info& info, const Namespaces& namespaces);

// A tag in a row, for QML: {"tag", "name", "owner", "change", "count", "automatic", "keeping", "removable"}; count: of
// media with it, -1 if not known; automatic: the server added it to the item, or to every item being edited; keeping:
// an automatic tag the user keeps, until saved; removable: false for one the server would put back
QVariantMap tagEntry(const TagName& tag,
                     TagRowsEditor::Change change,
                     int count = -1,
                     bool automatic = false,
                     bool keeping = false,
                     bool removable = true);

}  // namespace photobook::tag_editor
