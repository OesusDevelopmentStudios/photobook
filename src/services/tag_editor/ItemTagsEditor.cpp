/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "ItemTagsEditor.hpp"

#include <algorithm>

#include <KLocalizedString>

#include "Namespaces.hpp"
#include "hlp/TagNames.hpp"
#include "impl/NamespaceRows.hpp"

namespace photobook::tag_editor
{

ItemTagsEditor::ItemTagsEditor(connection::Connection* connection,
                               Namespaces* namespaces,
                               TagSuggestions::Purpose purpose,
                               QObject* parent)
    : TagChangesEditor(connection, namespaces, parent, purpose)
    , m_connection(connection)
{}

void ItemTagsEditor::startEditing()
{
    if (!canEdit() || m_editing)
    {
        return;
    }

    m_editing = true;
    namespaces().load();  // custom ones, and the allowed values; the built-in ones are known until then
    suggestions()->setExcludedTags(*m_tags);
    Q_EMIT editingChanged();
    updateRows();
}

bool ItemTagsEditor::addCheckedTag(const TagName& tag)
{
    const QString text = tag.text();
    const bool singleValue = namespaces().singleValueNames().contains(tag.namespaceName);
    if ((removals().contains(text) && !isAutomaticOnItem(text)) || (singleValue && hasTag(text)))
    {
        return restoreTag(text);  // the item's own tag back; an automatic value chosen again stays automatic
    }

    if (isAutomaticOnItem(text))
    {
        return setKept(text, true);  // typed again: the user's now
    }

    if (hasTag(text) || additions().contains(text))
    {
        setErrorMessage({});  // the item has it already
    }
    else
    {
        addNewTag(tag);
    }

    return true;
}

bool ItemTagsEditor::setSingleValue(const QString& namespaceName, const QString& typedName)
{
    if (!mayChange())
    {
        return false;
    }

    if (!typedName.trimmed().isEmpty())
    {
        return addTag(namespaceName, typedName);
    }

    // None: the item's tag in the namespace goes, and any added one.
    applyChanges(withoutNamespace(namespaceName, additions()),
                 withoutNamespace(namespaceName, removals()) + textsOf(tagsIn(namespaceName, *m_tags)));
    return true;
}

void ItemTagsEditor::cancel()
{
    if (m_editing && !isBusy())
    {
        endEditing();
    }
}

bool ItemTagsEditor::canEdit() const
{
    return m_tags.has_value();
}

bool ItemTagsEditor::isEditing() const
{
    return m_editing;
}

bool ItemTagsEditor::mayChange() const
{
    return m_editing && !isBusy();
}

bool ItemTagsEditor::hasTag(const QString& tag) const
{
    return m_tags->contains(tag);
}

void ItemTagsEditor::changesMade()
{
    suggestions()->setExcludedTags(tagsAfter());
}

QStringList ItemTagsEditor::tagsAfter() const
{
    return textsOf(tagsAfterChange(
        tagNamesOf(*m_tags), tagNamesOf(additions()), tagNamesOf(removals()), namespaces().singleValueNames()));
}

bool ItemTagsEditor::isHeld(const QString& tag) const
{
    return isHeldByOwner(tagFromServer(tag), tagNamesOf(tagsAfter()));
}

void ItemTagsEditor::updateRows()
{
    if (!m_tags.has_value())
    {
        rowsModel().setRows({});
        return;
    }

    if (!m_editing)
    {
        showItemTags();
        return;
    }

    const QStringList after = tagsAfter();
    QList<NamespaceRows::Row> rows = firstRows();
    for (const Namespaces::Info& info : namespaces().editable())
    {
        QList<QPair<TagName, Change>> entries;
        QString valueBefore;
        QString valueAfter;
        for (const QString& text : *m_tags + additions())
        {
            const TagName tag = tagFromServer(text);
            if (tag.namespaceName != info.name)
            {
                continue;
            }

            const bool own = m_tags->contains(text);
            const bool stays = after.contains(text) || isHeld(text);
            entries.append({tag, own ? (stays ? Change::Kept : Change::Removed) : Change::Added});
            if (own)
            {
                valueBefore = tag.nameWithOwner();
            }

            if (after.contains(text))
            {
                valueAfter = tag.nameWithOwner();
            }
        }

        std::ranges::sort(entries, {}, [](const auto& entry) { return entry.first.nameWithOwner(); });
        NamespaceRows::Row row = rowFor(info, namespaces());
        for (const auto& [tag, change] : entries)
        {
            const QString text = tag.text();
            const bool removable = change == Change::Added || !isHeld(text);
            row.tags.append(tagEntry(tag, change, countOf(text), isAutomatic(text), isBeingKept(text), removable));
        }

        if (row.dropdown)
        {
            row.offer(valueBefore);
            row.offer(valueAfter);
            row.value = valueAfter;
            row.changed = valueAfter != valueBefore;
        }

        rows.append(row);
    }

    // Those only the server sets: shown as they are, last, without controls
    for (const Namespaces::Info& info : namespaces().serverSet())
    {
        QList<TagName> tags = tagsIn(info.name, *m_tags);
        if (tags.isEmpty())
        {
            continue;
        }

        std::ranges::sort(tags, {}, &TagName::name);
        NamespaceRows::Row row;
        row.namespaceName = info.name;
        row.editable = false;
        for (const TagName& tag : tags)
        {
            row.tags.append(tagEntry(tag, Change::Kept, countOf(tag.text()), isAutomatic(tag.text())));
        }

        rows.append(row);
    }

    rowsModel().setRows(rows);
}

void ItemTagsEditor::showItemTags()
{
    // The server's order; a namespace it has not listed yet goes before those only the server sets.
    QStringList order;
    for (const Namespaces::Info& info : namespaces().editable())
    {
        order.append(info.name);
    }

    QStringList serverOnly;
    for (const Namespaces::Info& info : namespaces().serverSet())
    {
        serverOnly.append(info.name);
    }

    for (const TagName& tag : tagNamesOf(*m_tags))
    {
        if (!order.contains(tag.namespaceName) && !serverOnly.contains(tag.namespaceName))
        {
            order.append(tag.namespaceName);
        }
    }

    QList<NamespaceRows::Row> rows = firstRows();
    for (const QString& namespaceName : order + serverOnly)
    {
        QList<TagName> tags = tagsIn(namespaceName, *m_tags);
        if (tags.isEmpty())
        {
            continue;
        }

        std::ranges::sort(tags, {}, &TagName::name);
        NamespaceRows::Row row;
        row.namespaceName = namespaceName;
        for (const TagName& tag : tags)
        {
            row.tags.append(tagEntry(tag, Change::Kept, countOf(tag.text()), isAutomatic(tag.text())));
        }

        rows.append(row);
    }

    rowsModel().setRows(rows);
}

void ItemTagsEditor::endEditing()
{
    m_editing = false;
    dropChanges();
    suggestions()->setNamespaceName({});
    setErrorMessage({});
    Q_EMIT editingChanged();
    updateRows();
    announceHasChanges();
}

void ItemTagsEditor::setItemTags(const std::optional<QStringList>& tags)
{
    m_tags = tags;
    if (m_editing)
    {
        endEditing();
    }

    Q_EMIT itemChanged();
    updateRows();
}

server_client::ServerClient* ItemTagsEditor::startSaving()
{
    // Typed, not added yet: added now, as the user expects it saved. Refused: nothing is saved.
    if (!mayChange())
    {
        return nullptr;
    }

    if (!addTypedNames())
    {
        if (isCheckingAlbum())
        {
            continueOnceAdded([this]() { save(); });
        }

        return nullptr;
    }

    if (!hasChanges())
    {
        endEditing();
        return nullptr;
    }

    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        setErrorMessage(i18nc("@info", "Not connected to the server."));
        return nullptr;
    }

    setErrorMessage({});
    setBusy(true);
    return client;
}

bool ItemTagsEditor::setKept(const QString& /*tag*/, bool /*kept*/)
{
    return false;
}

QList<NamespaceRow> ItemTagsEditor::firstRows() const
{
    return {};
}

int ItemTagsEditor::countOf(const QString& /*tag*/) const
{
    return -1;
}

bool ItemTagsEditor::isAutomaticOnItem(const QString& /*tag*/) const
{
    return false;
}

bool ItemTagsEditor::isAutomatic(const QString& /*tag*/) const
{
    return false;
}

bool ItemTagsEditor::isBeingKept(const QString& /*tag*/) const
{
    return false;
}

}  // namespace photobook::tag_editor
