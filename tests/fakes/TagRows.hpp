/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QAbstractListModel>
#include <QVariantMap>

#include "TagRowsEditor.hpp"

namespace photobook::fakes
{

// A namespace's row in an edit view, by role name, e.g. row["value"]; empty if it has none
inline QVariantMap rowOf(const tag_editor::TagRowsEditor& editor, const QString& namespaceName)
{
    const QAbstractListModel* rows = editor.namespaceRows();
    const QHash<int, QByteArray> roles = rows->roleNames();
    for (int row = 0; row < rows->rowCount(); ++row)
    {
        const QModelIndex index = rows->index(row);
        if (index.data(roles.key("namespaceName")).toString() != namespaceName)
        {
            continue;
        }

        QVariantMap values;
        for (auto role = roles.cbegin(); role != roles.cend(); ++role)
        {
            values.insert(QString::fromLatin1(role.value()), index.data(role.key()));
        }

        return values;
    }

    return {};
}

}  // namespace photobook::fakes
