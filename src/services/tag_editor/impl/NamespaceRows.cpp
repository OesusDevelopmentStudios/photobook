/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "impl/NamespaceRows.hpp"

namespace photobook::tag_editor
{

void NamespaceRows::setRows(const QList<Row>& rows)
{
    if (!hasSameNamespaces(rows))
    {
        beginResetModel();
        m_rows = rows;
        endResetModel();
        return;
    }

    for (int row = 0; row < m_rows.size(); ++row)
    {
        if (m_rows.at(row) != rows.at(row))
        {
            m_rows[row] = rows.at(row);
            Q_EMIT dataChanged(index(row), index(row));
        }
    }
}

int NamespaceRows::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant NamespaceRows::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
    {
        return {};
    }

    const Row& row = m_rows.at(index.row());
    switch (role)
    {
    case NamespaceRole:
        return row.namespaceName;
    case DropdownRole:
        return row.dropdown;
    case FixedValuesRole:
        return row.fixedValues;
    case MandatoryRole:
        return row.mandatory;
    case KeepableRole:
        return row.keepable;
    case NoneTextRole:
        return row.noneText;
    case OptionsRole:
        return row.options;
    case ValueRole:
        return row.value;
    case ChangedRole:
        return row.changed;
    case EditableRole:
        return row.editable;
    case TagsRole:
        return row.tags;
    default:
        return {};
    }
}

QHash<int, QByteArray> NamespaceRows::roleNames() const
{
    return {
        {NamespaceRole, "namespaceName"},
        {DropdownRole, "dropdown"},
        {FixedValuesRole, "fixedValues"},
        {MandatoryRole, "mandatory"},
        {KeepableRole, "keepable"},
        {NoneTextRole, "noneText"},
        {OptionsRole, "options"},
        {ValueRole, "value"},
        {ChangedRole, "changed"},
        {TagsRole, "tags"},
        {EditableRole, "editable"},
    };
}

bool NamespaceRows::hasSameNamespaces(const QList<Row>& rows) const
{
    if (rows.size() != m_rows.size())
    {
        return false;
    }

    for (int row = 0; row < rows.size(); ++row)
    {
        if (rows.at(row).namespaceName != m_rows.at(row).namespaceName)
        {
            return false;
        }
    }

    return true;
}

void NamespaceRow::offer(const QString& name)
{
    if (!name.isEmpty() && !options.contains(name))
    {
        options.append(name);
    }
}

NamespaceRows::Row rowFor(const Namespaces::Info& info, const Namespaces& namespaces)
{
    NamespaceRows::Row row;
    row.namespaceName = info.name;
    row.dropdown = info.hasDropdown();
    row.fixedValues = info.allowedValues.has_value();
    row.mandatory = info.name == ratingNamespace;
    if (row.dropdown)
    {
        row.options = info.allowedValues.value_or(namespaces.knownValues(info.name));
    }

    return row;
}

QVariantMap
tagEntry(const TagName& tag, TagRowsEditor::Change change, int count, bool automatic, bool keeping, bool removable)
{
    return {
        {QStringLiteral("tag"), tag.text()},
        {QStringLiteral("name"), tag.name},
        {QStringLiteral("owner"), tag.owner},
        {QStringLiteral("change"), static_cast<int>(change)},  // a number, which QML compares with TagRowsEditor.Change
        {QStringLiteral("count"), count},
        {QStringLiteral("automatic"), automatic},
        {QStringLiteral("keeping"), keeping},
        {QStringLiteral("removable"), removable},
    };
}

}  // namespace photobook::tag_editor
