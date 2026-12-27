/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "TagEditor.hpp"

#include <algorithm>

#include <KLocalizedString>

#include "ErrorMessages.hpp"
#include "Namespaces.hpp"
#include "hlp/TagNames.hpp"

namespace photobook::tag_editor
{

TagEditor::TagEditor(connection::Connection* connection, Namespaces* namespaces, QObject* parent)
    : ItemTagsEditor(connection, namespaces, TagSuggestions::Purpose::Adding, parent)
    , m_connection(connection)
{
    // Counts belong to one server.
    connect(m_connection, &connection::Connection::stateChanged, this, [this]() {
        if (m_connection->state() != connection::Connection::State::LoggedIn)
        {
            m_counts.clear();
        }
    });
}

void TagEditor::setMedia(const std::optional<server_client::Media>& media)
{
    m_media = media;
    setItemTags(m_media.has_value() ? std::optional(m_media->tags) : std::nullopt);
    if (m_media.has_value() && !m_counts.contains(m_media->id))
    {
        loadCounts(m_media->id);
    }
}

bool TagEditor::setKept(const QString& tag, bool kept)
{
    const Namespaces::Info* info = namespaces().find(tagFromServer(tag).namespaceName);
    if (!isEditing() || isBusy() || !m_media->autoTags.contains(tag) || info == nullptr || !info->userEditable)
    {
        return false;
    }

    QStringList stillRemoved = removals();
    m_kept.removeAll(tag);
    if (kept)
    {
        stillRemoved.removeAll(tag);
        m_kept.append(tag);
    }

    applyChanges(additions(), stillRemoved);
    return true;
}

void TagEditor::save()
{
    if (startSaving() == nullptr)
    {
        return;
    }

    // The new albums first: the server would make one for a new album tag by itself, without its name and category.
    const int mediaId = m_media->id;
    createNewAlbums(additions()).then(this, [this, mediaId](const server_client::Result<void>& made) {
        if (!m_media.has_value() || m_media->id != mediaId)
        {
            setBusy(false);
            return;  // another item is shown by now
        }

        if (!made.has_value())
        {
            setBusy(false);
            setErrorMessage(server_client::describeError(made.error()));  // the changes stay, to save again
            return;
        }

        sendChanges(mediaId);
    });
}

void TagEditor::sendChanges(int mediaId)
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        setBusy(false);
        setErrorMessage(i18nc("@info", "Not connected to the server."));
        return;
    }

    client->changeMediaTags({mediaId}, server_client::TagChanges{additions() + m_kept, removals()})
        .then(this, [this, mediaId](const server_client::Result<QList<server_client::Media>>& answer) {
            setBusy(false);
            if (!m_media.has_value() || m_media->id != mediaId)
            {
                return;  // another item is shown by now
            }

            if (!answer.has_value())
            {
                setErrorMessage(
                    server_client::describeError(answer.error()));  // the changes stay, to fix and save again
                return;
            }

            // Not in the answer when it was deleted meanwhile
            const auto changed = std::ranges::find(*answer, mediaId, &server_client::Media::id);
            if (changed == answer->end())
            {
                setErrorMessage(i18nc("@info", "This item is no longer in the library."));
                return;
            }

            m_media = *changed;
            m_counts.remove(mediaId);  // its tags changed, so the counts did
            setItemTags(m_media->tags);
            loadCounts(mediaId);
            Q_EMIT saved(*changed);
        });
}

bool TagEditor::hasChanges() const
{
    return ItemTagsEditor::hasChanges() || !m_kept.isEmpty();
}

int TagEditor::countOf(const QString& tag) const
{
    const QHash<QString, int>* counts = m_counts.object(m_media->id);
    return counts != nullptr ? counts->value(tag, -1) : -1;
}

bool TagEditor::isAutomaticOnItem(const QString& tag) const
{
    return m_media->autoTags.contains(tag);
}

bool TagEditor::isBeingKept(const QString& tag) const
{
    return m_kept.contains(tag);
}

void TagEditor::changesMade()
{
    ItemTagsEditor::changesMade();
    const QStringList after = tagsAfter();
    m_kept.removeIf([&after](const QString& tag) { return !after.contains(tag); });  // removed, or replaced
}

void TagEditor::changesDropped()
{
    m_kept.clear();
}

bool TagEditor::isAutomatic(const QString& tag) const
{
    if (!m_media->autoTags.contains(tag) || m_kept.contains(tag))
    {
        return false;
    }

    // A copyright tag is the tagger's while every tag of its owner is: keeping one of them, or adding one, takes its
    // mark off too, also one of a game the owner owns (the item's copyright tags say whose each game is).
    const TagName name = tagFromServer(tag);
    if (name.namespaceName != copyrightNamespace)
    {
        return true;
    }

    QHash<QString, QString> games;
    for (const TagName& other : tagNamesOf(m_media->tags))
    {
        if (other.namespaceName == copyrightNamespace && !other.owner.isEmpty())
        {
            games.insert(other.name, other.owner);
        }
    }

    return std::ranges::none_of(m_kept + additions(), [&name, &games](const QString& text) {
        const QString owner = tagFromServer(text).owner;
        return !owner.isEmpty() && (owner == name.name || games.value(owner) == name.name);
    });
}

// Without an answer the tags are shown without counts.
void TagEditor::loadCounts(int mediaId)
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        return;
    }

    client->mediaTagCounts(mediaId).then(
        this, [this, mediaId](const server_client::Result<QList<server_client::TagCount>>& answer) {
            if (!answer.has_value())
            {
                return;
            }

            auto* counts = new QHash<QString, int>();
            for (const server_client::TagCount& tagCount : *answer)
            {
                counts->insert(tagCount.tag, tagCount.mediaCount);
            }

            m_counts.insert(mediaId, counts);  // the cache owns it now
            if (m_media.has_value() && m_media->id == mediaId && !isEditing())
            {
                updateRows();
            }
        });
}

}  // namespace photobook::tag_editor
