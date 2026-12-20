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

// A tag's entry in an edit view's rows: {"tag", "name", "owner", "change", ...}; empty if it is not shown
inline QVariantMap entryOf(const tag_editor::TagRowsEditor& editor, const QString& tagText)
{
    const QAbstractListModel* rows = editor.namespaceRows();
    const int tagsRole = rows->roleNames().key("tags");
    for (int row = 0; row < rows->rowCount(); ++row)
    {
        for (const QVariant& entry : rows->index(row).data(tagsRole).toList())
        {
            if (entry.toMap().value(QStringLiteral("tag")).toString() == tagText)
            {
                return entry.toMap();
            }
        }
    }

    return {};
}

// The tag is shown with the automatic mark: the server added it
inline bool isMarked(const tag_editor::TagRowsEditor& editor, const QString& tagText)
{
    return entryOf(editor, tagText).value(QStringLiteral("automatic")).toBool();
}

// An automatic tag the user keeps, until saved
inline bool isBeingKept(const tag_editor::TagRowsEditor& editor, const QString& tagText)
{
    return entryOf(editor, tagText).value(QStringLiteral("keeping")).toBool();
}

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
