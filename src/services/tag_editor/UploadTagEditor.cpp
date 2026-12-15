/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "UploadTagEditor.hpp"

#include <algorithm>

#include <QVariantMap>

#include "ErrorMessages.hpp"
#include "hlp/TagNames.hpp"
#include "impl/NamespaceRows.hpp"
#include "impl/Namespaces.hpp"

namespace photobook::tag_editor
{

UploadTagEditor::UploadTagEditor(connection::Connection* connection, QObject* parent)
    : TagRowsEditor(connection, parent)
{
    updateRows();
}

void UploadTagEditor::load()
{
    namespaces().load();
}

void UploadTagEditor::clear()
{
    if (isBusy())
    {
        return;
    }

    m_tags.clear();
    clearTypedNames();
    suggestions()->setExcludedTags({});
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

std::optional<QStringList> UploadTagEditor::tagsToUpload()
{
    if (!addTypedNames())
    {
        return std::nullopt;  // the reason is in errorMessage
    }

    return m_tags;
}

bool UploadTagEditor::addTag(const QString& namespaceName, const QString& typedName)
{
    if (isBusy())
    {
        return false;
    }

    const std::expected<TagName, QString> tag = tagFromTypedName(namespaceName, typedName);
    if (!tag.has_value())
    {
        setErrorMessage(tag.error());
        return false;
    }

    if (const std::optional<QString> problem = namespaces().notAllowedProblem(namespaceName, tag->name))
    {
        setErrorMessage(*problem);
        return false;
    }

    bool added = true;
    if (m_tags.contains(tag->text()))
    {
        setErrorMessage({});  // chosen already
    }
    else
    {
        // In a single-value namespace the newest tag wins, as on the server.
        const bool singleValue = namespaces().singleValueNames().contains(namespaceName);
        applyChanges((singleValue ? withoutNamespace(namespaceName) : m_tags) + QStringList{tag->text()});
        added = true;
    }

    if (added)
    {
        forgetTypedName(namespaceName);
    }

    return added;
}

bool UploadTagEditor::setSingleValue(const QString& namespaceName, const QString& typedName)
{
    if (typedName.trimmed().isEmpty())
    {
        keepValue(namespaceName);
        return !isBusy();
    }

    return addTag(namespaceName, typedName);
}

void UploadTagEditor::keepValue(const QString& namespaceName)
{
    if (!isBusy())
    {
        applyChanges(withoutNamespace(namespaceName));
    }
}

bool UploadTagEditor::removeTag(const QString& tag)
{
    if (isBusy() || !m_tags.contains(tag))
    {
        return false;
    }

    QStringList tags = m_tags;
    tags.removeAll(tag);
    applyChanges(tags);
    return true;
}

bool UploadTagEditor::restoreTag(const QString& /*tag*/)
{
    return false;
}

bool UploadTagEditor::hasChanges() const
{
    return !m_tags.isEmpty() || hasTypedNames();
}

void UploadTagEditor::applyChanges(const QStringList& tags)
{
    m_tags = tags;
    suggestions()->setExcludedTags(tags);
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

QStringList UploadTagEditor::withoutNamespace(const QString& namespaceName) const
{
    QStringList others = m_tags;
    others.removeIf([&](const QString& tag) { return tagFromServer(tag).namespaceName == namespaceName; });
    return others;
}

void UploadTagEditor::updateRows()
{
    QList<NamespaceRows::Row> rows;
    for (const Namespaces::Info& info : namespaces().editable())
    {
        QList<TagName> inNamespace;
        QVariantList tags;
        for (const QString& text : m_tags)
        {
            const TagName tag = tagFromServer(text);
            if (tag.namespaceName == info.name)
            {
                inNamespace.append(tag);
            }
        }

        std::ranges::sort(inNamespace, {}, &TagName::nameWithOwner);
        for (const TagName& tag : inNamespace)
        {
            tags.append(QVariantMap{
                {QStringLiteral("tag"), tag.text()},
                {QStringLiteral("name"), tag.name},
                {QStringLiteral("owner"), tag.owner},
                {QStringLiteral("change"), static_cast<int>(Change::Added)},
            });
        }

        NamespaceRows::Row row;
        row.namespaceName = info.name;
        row.dropdown = info.hasDropdown();
        row.fixedValues = info.allowedValues.has_value();
        row.tags = tags;
        if (row.dropdown)
        {
            row.value = inNamespace.isEmpty() ? QString() : inNamespace.first().nameWithOwner();
            row.changed = !row.value.isEmpty();
            row.options = info.allowedValues.value_or(namespaces().knownValues(info.name));
            if (!row.value.isEmpty() && !row.options.contains(row.value))
            {
                row.options.append(row.value);  // a new value typed in
            }
        }

        rows.append(row);
    }

    rowsModel().setRows(rows);
}

}  // namespace photobook::tag_editor
