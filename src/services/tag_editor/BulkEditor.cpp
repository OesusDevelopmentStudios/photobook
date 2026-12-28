/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "BulkEditor.hpp"

#include <algorithm>
#include <map>

#include <KLocalizedString>
#include <QHash>

#include "ErrorMessages.hpp"
#include "Namespaces.hpp"
#include "hlp/TagNames.hpp"
#include "impl/NamespaceRows.hpp"

namespace
{

using photobook::tag_editor::TagName;
using Change = photobook::tag_editor::TagRowsEditor::Change;

// How many of the items have each tag, by namespace. Counted in one pass: a selection may hold a thousand items.
QHash<QString, QHash<QString, int>> tagCountsByNamespace(const QList<photobook::tag_editor::BulkEditor::Item>& items)
{
    QHash<QString, int> counts;
    for (const photobook::tag_editor::BulkEditor::Item& item : items)
    {
        for (const QString& tag : item.tags)
        {
            ++counts[tag];
        }
    }

    QHash<QString, QHash<QString, int>> byNamespace;
    for (const auto& [tag, count] : counts.asKeyValueRange())
    {
        byNamespace[photobook::tag_editor::tagFromServer(tag).namespaceName].insert(tag, count);
    }

    return byNamespace;
}

}  // namespace

namespace photobook::tag_editor
{

BulkEditor::BulkEditor(connection::Connection* connection,
                       Namespaces* namespaces,
                       TagSuggestions::Purpose purpose,
                       QObject* parent)
    : TagChangesEditor(connection, namespaces, parent, purpose)
    , m_connection(connection)
{}

void BulkEditor::setItems(const QList<Item>& items)
{
    if (m_items.isEmpty() && !items.isEmpty())
    {
        namespaces().load();  // a new selection: the server's namespaces as they are now
    }

    m_items = items;
    Q_EMIT itemsChanged();
    updateRows();
}

bool BulkEditor::addCheckedTag(const TagName& tag)
{
    const QString text = tag.text();
    if (removals().contains(text))
    {
        return restoreTag(text);
    }

    if (additions().contains(text) || countWith(text) == itemCount())
    {
        setErrorMessage({});  // every item has it already
    }
    else
    {
        addNewTag(tag);
    }

    return true;
}

bool BulkEditor::setSingleValue(const QString& namespaceName, const QString& typedName)
{
    if (!mayChange())
    {
        return false;
    }

    // None for any item: every tag of the namespace goes.
    if (typedName.trimmed().isEmpty())
    {
        QStringList removed = withoutNamespace(namespaceName, removals());
        for (const Item& item : std::as_const(m_items))
        {
            for (const QString& tag : item.tags)
            {
                if (tagFromServer(tag).namespaceName == namespaceName && !removed.contains(tag))
                {
                    removed.append(tag);
                }
            }
        }

        applyChanges(withoutNamespace(namespaceName, additions()), removed);
        return true;
    }

    const std::optional<TagName> tag = checkedTag(namespaceName, typedName);
    if (!tag.has_value())
    {
        return false;
    }

    // The same for every item; one that has it already keeps it.
    QStringList added = withoutNamespace(namespaceName, additions());
    if (countWith(tag->text()) < itemCount())
    {
        added.append(tag->text());
    }

    applyChanges(added, withoutNamespace(namespaceName, removals()));
    return true;
}

void BulkEditor::apply()
{
    if (!mayChange())
    {
        return;
    }

    if (itemCount() > maximumItemCount)
    {
        setErrorMessage(tooManyMessage());
        return;
    }

    // Typed, not added yet: added now, as the user expects it applied. Refused: nothing is sent.
    if (!addTypedNames())
    {
        if (isCheckingAlbum())
        {
            continueOnceAdded([this]() { apply(); });
        }

        return;
    }

    if (!hasChanges())
    {
        return;
    }

    // The new albums first: the server would make one for a new album tag by itself, without its name and category.
    setErrorMessage({});
    setBusy(true);
    createNewAlbums(additions()).then(this, [this](const server_client::Result<void>& made) {
        if (!made.has_value())
        {
            setBusy(false);
            setErrorMessage(server_client::describeError(made.error()));  // the changes stay, to apply again
            return;
        }

        sendChanges();
    });
}

void BulkEditor::sendChanges()
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        setBusy(false);
        setErrorMessage(i18nc("@info", "Not connected to the server."));
        return;
    }

    send(*client, server_client::TagChanges{additions(), removals()});
}

void BulkEditor::finishRefused(const server_client::ApiError& error)
{
    setBusy(false);
    setErrorMessage(server_client::describeError(error));
}

void BulkEditor::finishApplied(const QList<Item>& items)
{
    setBusy(false);
    m_items = items;
    startOver();
    Q_EMIT applied();
}

void BulkEditor::clear()
{
    if (!isBusy())
    {
        startOver();
    }
}

int BulkEditor::itemCount() const
{
    return static_cast<int>(m_items.size());
}

int BulkEditor::maximumItemCountForQml() const
{
    return maximumItemCount;
}

QList<NamespaceRow> BulkEditor::firstRows() const
{
    return {};
}

bool BulkEditor::mayChange() const
{
    return !isBusy() && !m_items.isEmpty();
}

bool BulkEditor::hasTag(const QString& tag) const
{
    return countWith(tag) > 0;
}

int BulkEditor::countWith(const QString& tag) const
{
    return static_cast<int>(std::ranges::count_if(m_items, [&](const Item& item) { return item.tags.contains(tag); }));
}

bool BulkEditor::isHeld(const QString& tag) const
{
    const TagName name = tagFromServer(tag);
    if (name.namespaceName != copyrightNamespace)
    {
        return false;
    }

    const QList<TagName> added = tagNamesOf(additions());
    const QList<TagName> removed = tagNamesOf(removals());
    const QSet<QString> singleValue = namespaces().singleValueNames();
    return std::ranges::all_of(m_items, [&](const Item& item) {
        return isHeldByOwner(name, tagsAfterChange(tagNamesOf(item.tags), added, removed, singleValue));
    });
}

bool BulkEditor::isAutomaticOnAll(const QString& tag) const
{
    return std::ranges::all_of(m_items, [&](const Item& item) { return item.automaticTags.contains(tag); });
}

void BulkEditor::updateRows()
{
    if (m_items.isEmpty())
    {
        rowsModel().setRows({});
        return;
    }

    const QSet<QString> singleValue = namespaces().singleValueNames();
    const QHash<QString, QHash<QString, int>> tagCounts = tagCountsByNamespace(m_items);
    QList<NamespaceRows::Row> rows = firstRows();
    for (const Namespaces::Info& info : namespaces().editable())
    {
        // The tags all selected items share in the namespace, those to be removed, and those to be added, by
        // name. A tag only some have is not shown, unless its removal is pending, e.g. from an earlier selection.
        // In a single-value namespace an added tag replaces the others.
        const bool addingHere = withoutNamespace(info.name, additions()).size() < additions().size();
        const bool replacing = addingHere && singleValue.contains(info.name);
        std::map<QString, Change> changes;
        QStringList presentNames;  // of any selected item, for the dropdown
        for (const auto& [text, count] : tagCounts.value(info.name).asKeyValueRange())
        {
            presentNames.append(tagFromServer(text).nameWithOwner());
            if (count == itemCount() || removals().contains(text))
            {
                const bool replaced = replacing && !additions().contains(text);
                const bool goes = (removals().contains(text) || replaced) && !isHeld(text);
                changes[text] = goes ? Change::Removed : Change::Kept;
            }
        }

        presentNames.sort();

        QString addedValue;
        for (const QString& text : additions())
        {
            if (tagFromServer(text).namespaceName == info.name)
            {
                changes[text] = Change::Added;
                addedValue = tagFromServer(text).nameWithOwner();
            }
        }

        NamespaceRows::Row row = rowFor(info, namespaces());
        row.keepable = true;
        QString sharedValue;  // a single-value namespace's, if all have it and it stays
        bool anyPresent = false;
        bool allRemoved = true;
        for (const auto& [text, change] : changes)
        {
            const TagName tag = tagFromServer(text);
            const bool removable = change == Change::Added || !isHeld(text);
            row.tags.append(tagEntry(tag, change, -1, isAutomaticOnAll(text), false, removable));
            if (change == Change::Kept)
            {
                sharedValue = tag.nameWithOwner();
            }

            if (change != Change::Added)
            {
                anyPresent = true;
                allRemoved = allRemoved && change == Change::Removed;
            }
        }

        if (row.dropdown)
        {
            for (const QString& name : presentNames + QStringList{addedValue})
            {
                row.offer(name);
            }

            // A value for all, none for all, or kept as is: then the value all share, if they do
            row.changed = !addedValue.isEmpty() || (anyPresent && allRemoved);
            row.value = row.changed ? addedValue : sharedValue;
        }

        rows.append(row);
    }

    rowsModel().setRows(rows);
}

void BulkEditor::startOver()
{
    dropChanges();
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

}  // namespace photobook::tag_editor
