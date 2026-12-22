/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "BulkTagEditor.hpp"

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

// How many of the media have each tag, by namespace. Counted in one pass: a selection may hold a thousand items.
QHash<QString, QHash<QString, int>> tagCountsByNamespace(const QList<photobook::server_client::Media>& media)
{
    QHash<QString, int> counts;
    for (const photobook::server_client::Media& item : media)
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

BulkTagEditor::BulkTagEditor(connection::Connection* connection, Namespaces* namespaces, QObject* parent)
    : TagRowsEditor(connection, namespaces, parent)
    , m_connection(connection)
{}

void BulkTagEditor::setMedia(const QList<server_client::Media>& media)
{
    if (m_media.isEmpty() && !media.isEmpty())
    {
        namespaces().load();  // a new selection: the server's namespaces as they are now
    }

    m_media = media;
    Q_EMIT mediaChanged();
    updateRows();
}

bool BulkTagEditor::addTag(const QString& namespaceName, const QString& typedName)
{
    if (isBusy() || m_media.isEmpty())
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
    // An album some of the media are in exists.
    if (!m_removals.contains(text) && !m_additions.contains(text) && countWith(text) == 0 &&
        !mayAddNow(*tag, typedName))
    {
        return false;
    }

    if (m_removals.contains(text))
    {
        added = restoreTag(text);
    }
    else if (m_additions.contains(text) || countWith(text) == mediaCount())
    {
        setErrorMessage({});
        added = true;  // every item has it already
    }
    else
    {
        // In a single-value namespace the newest addition wins, as on the server.
        const bool singleValue = namespaces().singleValueNames().contains(namespaceName);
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

bool BulkTagEditor::setSingleValue(const QString& namespaceName, const QString& typedName)
{
    if (isBusy() || m_media.isEmpty())
    {
        return false;
    }

    // None for any item: every tag of the namespace goes.
    if (typedName.trimmed().isEmpty())
    {
        QStringList removals = withoutNamespace(namespaceName, m_removals);
        for (const server_client::Media& item : std::as_const(m_media))
        {
            for (const QString& tag : item.tags)
            {
                if (tagFromServer(tag).namespaceName == namespaceName && !removals.contains(tag))
                {
                    removals.append(tag);
                }
            }
        }

        applyChanges(withoutNamespace(namespaceName, m_additions), removals);
        return true;
    }

    const std::optional<TagName> tag = checkedTag(namespaceName, typedName);
    if (!tag.has_value())
    {
        return false;
    }

    // The same for every item; one that has it already keeps it.
    QStringList additions = withoutNamespace(namespaceName, m_additions);
    if (countWith(tag->text()) < mediaCount())
    {
        additions.append(tag->text());
    }

    applyChanges(additions, withoutNamespace(namespaceName, m_removals));
    return true;
}

void BulkTagEditor::keepValue(const QString& namespaceName)
{
    if (!isBusy())
    {
        applyChanges(withoutNamespace(namespaceName, m_additions), withoutNamespace(namespaceName, m_removals));
    }
}

bool BulkTagEditor::removeTag(const QString& tag)
{
    if (isBusy())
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

    if (countWith(tag) > 0 && !m_removals.contains(tag) && !isHeldOnAll(tag))
    {
        applyChanges(m_additions, m_removals + QStringList{tag});
        return true;
    }

    return false;
}

bool BulkTagEditor::restoreTag(const QString& tag)
{
    if (isBusy())
    {
        return false;
    }

    QStringList removals = m_removals;
    removals.removeAll(tag);

    // A tag replaced by an addition in a single-value namespace stays when that addition goes.
    const QString namespaceName = tagFromServer(tag).namespaceName;
    const bool singleValue = namespaces().singleValueNames().contains(namespaceName);
    applyChanges(singleValue ? withoutNamespace(namespaceName, m_additions) : m_additions, removals);
    return true;
}

void BulkTagEditor::apply()
{
    if (isBusy() || m_media.isEmpty())
    {
        return;
    }

    if (mediaCount() > maximumMediaCount)
    {
        setErrorMessage(i18nc("@info %1 is the most items, %2 how many are selected",
                              "At most %1 items can be changed at once; %2 are selected.",
                              maximumMediaCount,
                              mediaCount()));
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
    createNewAlbums(m_additions).then(this, [this](const server_client::Result<void>& made) {
        if (!made.has_value())
        {
            setBusy(false);
            setErrorMessage(server_client::describeError(made.error()));  // the changes stay, to apply again
            return;
        }

        sendChanges();
    });
}

void BulkTagEditor::sendChanges()
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        setBusy(false);
        setErrorMessage(i18nc("@info", "Not connected to the server."));
        return;
    }

    QList<int> mediaIds;
    for (const server_client::Media& item : std::as_const(m_media))
    {
        mediaIds.append(item.id);
    }

    client->changeMediaTags(mediaIds, server_client::TagChanges{m_additions, m_removals})
        .then(this, [this](const server_client::Result<QList<server_client::Media>>& answer) {
            setBusy(false);
            if (!answer.has_value())
            {
                setErrorMessage(
                    server_client::describeError(answer.error()));  // the changes stay, to fix and apply again
                return;
            }

            for (const server_client::Media& changed : *answer)
            {
                const auto shown = std::ranges::find(m_media, changed.id, &server_client::Media::id);
                if (shown != m_media.end())
                {
                    *shown = changed;
                }
            }

            dropChanges();
            updateRows();
            Q_EMIT applied();
            for (const server_client::Media& changed : *answer)
            {
                Q_EMIT mediaUpdated(changed);
            }
        });
}

void BulkTagEditor::clear()
{
    if (!isBusy())
    {
        dropChanges();
    }
}

int BulkTagEditor::mediaCount() const
{
    return static_cast<int>(m_media.size());
}

bool BulkTagEditor::hasChanges() const
{
    return !m_additions.isEmpty() || !m_removals.isEmpty() || hasTypedNames();
}

int BulkTagEditor::maximumMediaCountForQml() const
{
    return maximumMediaCount;
}

void BulkTagEditor::applyChanges(const QStringList& additions, const QStringList& removals)
{
    m_additions = additions;
    m_removals = removals;
    forgetNewAlbumsNotIn(additions);
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

int BulkTagEditor::countWith(const QString& tag) const
{
    return static_cast<int>(
        std::ranges::count_if(m_media, [&](const server_client::Media& item) { return item.tags.contains(tag); }));
}

bool BulkTagEditor::isHeldOnAll(const QString& tag) const
{
    const TagName name = tagFromServer(tag);
    if (name.namespaceName != copyrightNamespace)
    {
        return false;
    }

    const QList<TagName> additions = tagNamesOf(m_additions);
    const QList<TagName> removals = tagNamesOf(m_removals);
    const QSet<QString> singleValue = namespaces().singleValueNames();
    return std::ranges::all_of(m_media, [&](const server_client::Media& item) {
        return isHeldByOwner(name, tagsAfterChange(tagNamesOf(item.tags), additions, removals, singleValue));
    });
}

bool BulkTagEditor::isAutomaticOnAll(const QString& tag) const
{
    return std::ranges::all_of(m_media, [&](const server_client::Media& item) { return item.autoTags.contains(tag); });
}

void BulkTagEditor::updateRows()
{
    if (m_media.isEmpty())
    {
        rowsModel().setRows({});
        return;
    }

    const QSet<QString> singleValue = namespaces().singleValueNames();
    const QHash<QString, QHash<QString, int>> tagCounts = tagCountsByNamespace(m_media);
    QList<NamespaceRows::Row> rows;
    for (const Namespaces::Info& info : namespaces().editable())
    {
        // The tags all selected media share in the namespace, those to be removed, and those to be added, by
        // name. A tag only some have is not shown, unless its removal is pending, e.g. from an earlier selection.
        // In a single-value namespace an added tag replaces the others.
        const bool addingHere = withoutNamespace(info.name, m_additions).size() < m_additions.size();
        const bool replacing = addingHere && singleValue.contains(info.name);
        std::map<QString, Change> changes;
        QStringList presentNames;  // of any selected item, for the dropdown
        for (const auto& [text, count] : tagCounts.value(info.name).asKeyValueRange())
        {
            presentNames.append(tagFromServer(text).nameWithOwner());
            if (count == mediaCount() || m_removals.contains(text))
            {
                const bool replaced = replacing && !m_additions.contains(text);
                const bool goes = (m_removals.contains(text) || replaced) && !isHeldOnAll(text);
                changes[text] = goes ? Change::Removed : Change::Kept;
            }
        }

        presentNames.sort();

        QString addedValue;
        for (const QString& text : m_additions)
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
            const bool removable = change == Change::Added || !isHeldOnAll(text);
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

void BulkTagEditor::dropChanges()
{
    m_additions.clear();
    m_removals.clear();
    forgetAlbums();
    clearTypedNames();
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

}  // namespace photobook::tag_editor
