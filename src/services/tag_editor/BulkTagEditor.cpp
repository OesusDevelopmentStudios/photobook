/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "BulkTagEditor.hpp"

#include <algorithm>
#include <map>
#include <memory>

#include <KLocalizedString>
#include <QHash>
#include <QVariantMap>

#include "ErrorMessages.hpp"
#include "hlp/TagNames.hpp"
#include "impl/NamespaceRows.hpp"
#include "impl/Namespaces.hpp"

namespace
{

using photobook::tag_editor::TagName;
using Change = photobook::tag_editor::TagRowsEditor::Change;

QVariantMap tagEntry(const TagName& tag, Change change)
{
    return {
        {QStringLiteral("tag"), tag.text()},
        {QStringLiteral("name"), tag.name},
        {QStringLiteral("owner"), tag.owner},
        {QStringLiteral("change"), static_cast<int>(change)},
    };
}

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

BulkTagEditor::BulkTagEditor(connection::Connection* connection, QObject* parent)
    : TagRowsEditor(parent)
    , m_connection(connection)
    , m_suggestions(std::make_unique<TagSuggestions>(connection))
    , m_namespaces(std::make_unique<Namespaces>(connection))
    , m_rows(std::make_unique<NamespaceRows>())
{
    connect(m_namespaces.get(), &Namespaces::changed, this, &BulkTagEditor::updateRows);
}

BulkTagEditor::~BulkTagEditor() = default;

void BulkTagEditor::setMedia(const QList<server_client::Media>& media)
{
    if (m_media.isEmpty() && !media.isEmpty())
    {
        m_namespaces->load();  // a new selection: the server's namespaces as they are now
    }

    m_media = media;
    Q_EMIT mediaChanged();
    updateRows();
}

bool BulkTagEditor::addTag(const QString& namespaceName, const QString& typedName)
{
    if (m_applying || m_media.isEmpty())
    {
        return false;
    }

    const std::expected<TagName, QString> tag = tagFromTypedName(namespaceName, typedName);
    if (!tag.has_value())
    {
        setErrorMessage(tag.error());
        return false;
    }

    if (const std::optional<QString> problem = m_namespaces->notAllowedProblem(namespaceName, tag->name))
    {
        setErrorMessage(*problem);
        return false;
    }

    bool added = false;
    const QString text = tag->text();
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
        const bool singleValue = m_namespaces->singleValueNames().contains(namespaceName);
        const QStringList others = singleValue ? withoutNamespace(m_additions, namespaceName) : m_additions;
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
    if (m_applying || m_media.isEmpty())
    {
        return false;
    }

    // None for any item: every tag of the namespace goes.
    if (typedName.trimmed().isEmpty())
    {
        QStringList removals = withoutNamespace(m_removals, namespaceName);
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

        applyChanges(withoutNamespace(m_additions, namespaceName), removals);
        return true;
    }

    const std::expected<TagName, QString> tag = tagFromTypedName(namespaceName, typedName);
    if (!tag.has_value())
    {
        setErrorMessage(tag.error());
        return false;
    }

    if (const std::optional<QString> problem = m_namespaces->notAllowedProblem(namespaceName, tag->name))
    {
        setErrorMessage(*problem);
        return false;
    }

    // The same for every item; one that has it already keeps it.
    QStringList additions = withoutNamespace(m_additions, namespaceName);
    if (countWith(tag->text()) < mediaCount())
    {
        additions.append(tag->text());
    }

    applyChanges(additions, withoutNamespace(m_removals, namespaceName));
    return true;
}

void BulkTagEditor::keepValue(const QString& namespaceName)
{
    if (!m_applying)
    {
        applyChanges(withoutNamespace(m_additions, namespaceName), withoutNamespace(m_removals, namespaceName));
    }
}

bool BulkTagEditor::removeTag(const QString& tag)
{
    if (m_applying)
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

    if (countWith(tag) > 0 && !m_removals.contains(tag))
    {
        applyChanges(m_additions, m_removals + QStringList{tag});
        return true;
    }

    return false;
}

bool BulkTagEditor::restoreTag(const QString& tag)
{
    if (m_applying)
    {
        return false;
    }

    QStringList removals = m_removals;
    removals.removeAll(tag);

    // A tag replaced by an addition in a single-value namespace stays when that addition goes.
    const QString namespaceName = tagFromServer(tag).namespaceName;
    const bool singleValue = m_namespaces->singleValueNames().contains(namespaceName);
    applyChanges(singleValue ? withoutNamespace(m_additions, namespaceName) : m_additions, removals);
    return true;
}

void BulkTagEditor::apply()
{
    if (m_applying || m_media.isEmpty())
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
    if (!addTypedNames() || !hasChanges())
    {
        return;
    }

    server_client::ServerClient* client = m_connection->client();
    if (client == nullptr)
    {
        setErrorMessage(i18nc("@info", "Not connected to the server."));
        return;
    }

    QList<int> mediaIds;
    for (const server_client::Media& item : std::as_const(m_media))
    {
        mediaIds.append(item.id);
    }

    setErrorMessage({});
    setApplying(true);
    client->changeMediaTags(mediaIds, server_client::TagChanges{m_additions, m_removals})
        .then(this, [this](const server_client::Result<QList<server_client::Media>>& answer) {
            setApplying(false);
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
    if (!m_applying)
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

bool BulkTagEditor::isApplying() const
{
    return m_applying;
}

bool BulkTagEditor::isBusy() const
{
    return m_applying;
}

QAbstractListModel* BulkTagEditor::namespaceRows() const
{
    return m_rows.get();
}

QString BulkTagEditor::errorMessage() const
{
    return m_errorMessage;
}

TagSuggestions* BulkTagEditor::suggestions() const
{
    return m_suggestions.get();
}

int BulkTagEditor::maximumMediaCountForQml() const
{
    return maximumMediaCount;
}

void BulkTagEditor::applyChanges(const QStringList& additions, const QStringList& removals)
{
    m_additions = additions;
    m_removals = removals;
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

QStringList BulkTagEditor::withoutNamespace(const QStringList& tags, const QString& namespaceName) const
{
    QStringList others = tags;
    others.removeIf([&](const QString& tag) { return tagFromServer(tag).namespaceName == namespaceName; });
    return others;
}

int BulkTagEditor::countWith(const QString& tag) const
{
    return static_cast<int>(
        std::ranges::count_if(m_media, [&](const server_client::Media& item) { return item.tags.contains(tag); }));
}

void BulkTagEditor::updateRows()
{
    if (m_media.isEmpty())
    {
        m_rows->setRows({});
        return;
    }

    const QSet<QString> singleValue = m_namespaces->singleValueNames();
    const QHash<QString, QHash<QString, int>> tagCounts = tagCountsByNamespace(m_media);
    QList<NamespaceRows::Row> rows;
    for (const Namespaces::Info& info : m_namespaces->editable())
    {
        // The tags all selected media share in the namespace, those to be removed, and those to be added, by
        // name. A tag only some have is not shown, unless its removal is pending, e.g. from an earlier selection.
        // In a single-value namespace an added tag replaces the others.
        const bool addingHere = withoutNamespace(m_additions, info.name).size() < m_additions.size();
        const bool replacing = addingHere && singleValue.contains(info.name);
        std::map<QString, Change> changes;
        QStringList presentNames;  // of any selected item, for the dropdown
        for (const auto& [text, count] : tagCounts.value(info.name).asKeyValueRange())
        {
            presentNames.append(tagFromServer(text).nameWithOwner());
            if (count == mediaCount() || m_removals.contains(text))
            {
                const bool replaced = replacing && !m_additions.contains(text);
                changes[text] = m_removals.contains(text) || replaced ? Change::Removed : Change::Kept;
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

        QVariantList tags;
        QString sharedValue;  // a single-value namespace's, if all have it and it stays
        bool anyPresent = false;
        bool allRemoved = true;
        for (const auto& [text, change] : changes)
        {
            const TagName tag = tagFromServer(text);
            tags.append(tagEntry(tag, change));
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

        NamespaceRows::Row row;
        row.namespaceName = info.name;
        row.dropdown = info.hasDropdown();
        row.fixedValues = info.allowedValues.has_value();
        row.keepable = true;
        row.tags = tags;
        if (row.dropdown)
        {
            row.options = info.allowedValues.value_or(m_namespaces->knownValues(info.name));
            for (const QString& name : presentNames + QStringList{addedValue})
            {
                if (!name.isEmpty() && !row.options.contains(name))
                {
                    row.options.append(name);
                }
            }

            // A value for all, none for all, or kept as is: then the value all share, if they do
            row.changed = !addedValue.isEmpty() || (anyPresent && allRemoved);
            row.value = row.changed ? addedValue : sharedValue;
        }

        rows.append(row);
    }

    m_rows->setRows(rows);
}

void BulkTagEditor::dropChanges()
{
    m_additions.clear();
    m_removals.clear();
    clearTypedNames();
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

void BulkTagEditor::setApplying(bool applying)
{
    if (applying != m_applying)
    {
        m_applying = applying;
        Q_EMIT applyingChanged();
        Q_EMIT busyChanged();
    }
}

void BulkTagEditor::setErrorMessage(const QString& message)
{
    if (message != m_errorMessage)
    {
        m_errorMessage = message;
        Q_EMIT errorMessageChanged();
    }
}

}  // namespace photobook::tag_editor
