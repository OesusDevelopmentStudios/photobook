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
    : TagRowsEditor(connection, namespaces, parent, purpose)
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

bool ItemTagsEditor::addTag(const QString& namespaceName, const QString& typedName)
{
    if (!m_editing || isBusy())
    {
        return false;
    }

    const std::optional<TagName> tag = checkedTag(namespaceName, typedName);
    if (!tag.has_value())
    {
        return false;
    }

    bool added = false;
    const QString text = tag->text();
    if (!m_tags->contains(text) && !m_additions.contains(text) && !mayAddNow(*tag, typedName))
    {
        return false;
    }

    const bool singleValue = namespaces().singleValueNames().contains(namespaceName);
    if ((m_removals.contains(text) && !isAutomaticOnItem(text)) || (singleValue && m_tags->contains(text)))
    {
        added = restoreTag(text);  // the item's own tag back; an automatic value chosen again stays automatic
    }
    else if (isAutomaticOnItem(text))
    {
        added = setKept(text, true);  // typed again: the user's now
    }
    else if (m_tags->contains(text) || m_additions.contains(text))
    {
        setErrorMessage({});
        added = true;  // the item has it already
    }
    else
    {
        // In a single-value namespace the newest addition wins, as on the server.
        const QStringList others = singleValue ? withoutNamespace(namespaceName, m_additions) : m_additions;
        applyChanges(others + QStringList{text}, m_removals);
        added = true;
    }

    if (added)
    {
        forgetTypedName(namespaceName);
    }

    return added;
}

bool ItemTagsEditor::setSingleValue(const QString& namespaceName, const QString& typedName)
{
    if (!m_editing || isBusy())
    {
        return false;
    }

    if (!typedName.trimmed().isEmpty())
    {
        return addTag(namespaceName, typedName);
    }

    // None: the item's tag in the namespace goes, and any added one.
    applyChanges(withoutNamespace(namespaceName, m_additions),
                 withoutNamespace(namespaceName, m_removals) + textsOf(tagsIn(namespaceName, *m_tags)));
    return true;
}

void ItemTagsEditor::keepValue(const QString& namespaceName)
{
    if (!m_editing || isBusy())
    {
        return;
    }

    applyChanges(withoutNamespace(namespaceName, m_additions), withoutNamespace(namespaceName, m_removals));
}

bool ItemTagsEditor::removeTag(const QString& tag)
{
    if (!m_editing || isBusy())
    {
        return false;
    }

    if (m_additions.contains(tag))
    {
        QStringList additions = m_additions;
        additions.removeAll(tag);
        applyChanges(additions, m_removals);
        return true;
    }

    if (m_tags->contains(tag) && !m_removals.contains(tag) && !isHeld(tag))
    {
        applyChanges(m_additions, m_removals + QStringList{tag});
        return true;
    }

    return false;
}

bool ItemTagsEditor::restoreTag(const QString& tag)
{
    if (!m_editing || isBusy() || !m_tags->contains(tag))
    {
        return false;
    }

    QStringList removals = m_removals;
    removals.removeAll(tag);

    // A tag replaced by an addition in a single-value namespace comes back when that addition goes.
    const QString namespaceName = tagFromServer(tag).namespaceName;
    const bool singleValue = namespaces().singleValueNames().contains(namespaceName);
    applyChanges(singleValue ? withoutNamespace(namespaceName, m_additions) : m_additions, removals);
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

bool ItemTagsEditor::hasChanges() const
{
    return !m_additions.isEmpty() || !m_removals.isEmpty() || hasTypedNames();
}

void ItemTagsEditor::applyChanges(const QStringList& additions, const QStringList& removals)
{
    m_additions = additions;
    m_removals = removals;
    forgetNewAlbumsNotIn(additions);
    const QStringList after = tagsAfter(additions, removals);
    changesMade(after);
    suggestions()->setExcludedTags(after);
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

QStringList ItemTagsEditor::tagsAfter(const QStringList& additions, const QStringList& removals) const
{
    return textsOf(tagsAfterChange(
        tagNamesOf(*m_tags), tagNamesOf(additions), tagNamesOf(removals), namespaces().singleValueNames()));
}

bool ItemTagsEditor::isHeld(const QString& tag) const
{
    return isHeldByOwner(tagFromServer(tag), tagNamesOf(tagsAfter(m_additions, m_removals)));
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

    const QStringList after = tagsAfter(m_additions, m_removals);
    QList<NamespaceRows::Row> rows = firstRows();
    for (const Namespaces::Info& info : namespaces().editable())
    {
        QList<QPair<TagName, Change>> entries;
        QString valueBefore;
        QString valueAfter;
        for (const QString& text : *m_tags + m_additions)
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
    m_additions.clear();
    m_removals.clear();
    changesDropped();
    forgetAlbums();
    clearTypedNames();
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
    if (!m_editing || isBusy())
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

void ItemTagsEditor::changesMade(const QStringList& /*tagsAfter*/) {}

void ItemTagsEditor::changesDropped() {}

const QStringList& ItemTagsEditor::additions() const
{
    return m_additions;
}

const QStringList& ItemTagsEditor::removals() const
{
    return m_removals;
}

}  // namespace photobook::tag_editor
