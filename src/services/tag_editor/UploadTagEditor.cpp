/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "UploadTagEditor.hpp"

#include <algorithm>

#include "ErrorMessages.hpp"
#include "Namespaces.hpp"
#include "hlp/TagNames.hpp"
#include "impl/NamespaceRows.hpp"

namespace photobook::tag_editor
{

UploadTagEditor::UploadTagEditor(connection::Connection* connection, Namespaces* namespaces, QObject* parent)
    : TagRowsEditor(connection, namespaces, parent)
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
    forgetAlbums();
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

void UploadTagEditor::prepareUpload(std::function<void(const QStringList&)> then)
{
    if (isBusy())
    {
        return;
    }

    const std::optional<QStringList> tags = tagsToUpload();
    if (!tags.has_value())
    {
        if (isCheckingAlbum())
        {
            continueOnceAdded([this, then]() { prepareUpload(then); });
        }

        return;
    }

    // The new albums first: the server would make one for a new album tag by itself, without its name and category.
    setErrorMessage({});
    setBusy(true);
    createNewAlbums(*tags).then(this, [this, then, tags = *tags](const server_client::Result<void>& made) {
        setBusy(false);
        if (!made.has_value())
        {
            setErrorMessage(server_client::describeError(made.error()));  // the tags stay, to upload again
            return;
        }

        then(tags);
    });
}

bool UploadTagEditor::addTag(const QString& namespaceName, const QString& typedName)
{
    if (isBusy())
    {
        return false;
    }

    const std::optional<TagName> tag = checkedTag(namespaceName, typedName);
    if (!tag.has_value())
    {
        return false;
    }

    if (!m_tags.contains(tag->text()) && !mayAddNow(*tag, typedName))
    {
        return false;
    }

    if (m_tags.contains(tag->text()))
    {
        setErrorMessage({});  // chosen already
    }
    else
    {
        // In a single-value namespace the newest tag wins, as on the server.
        const bool singleValue = namespaces().singleValueNames().contains(namespaceName);
        applyChanges((singleValue ? withoutNamespace(namespaceName, m_tags) : m_tags) + QStringList{tag->text()});
    }

    forgetTypedName(namespaceName);
    return true;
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
        applyChanges(withoutNamespace(namespaceName, m_tags));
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
    forgetNewAlbumsNotIn(tags);
    suggestions()->setExcludedTags(tags);
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

void UploadTagEditor::updateRows()
{
    QList<NamespaceRows::Row> rows;
    for (const Namespaces::Info& info : namespaces().editable())
    {
        QList<TagName> tags = tagsIn(info.name, m_tags);
        std::ranges::sort(tags, {}, &TagName::nameWithOwner);
        NamespaceRows::Row row = rowFor(info, namespaces());
        for (const TagName& tag : tags)
        {
            row.tags.append(tagEntry(tag, Change::Added));
        }

        if (row.dropdown && !tags.isEmpty())
        {
            row.value = tags.first().nameWithOwner();
            row.changed = true;
            row.offer(row.value);
        }

        rows.append(row);
    }

    rowsModel().setRows(rows);
}

}  // namespace photobook::tag_editor
