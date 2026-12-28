/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "BulkAlbumEditor.hpp"

#include <algorithm>

#include <KLocalizedString>

#include "Namespaces.hpp"
#include "hlp/TagNames.hpp"
#include "impl/NamespaceRows.hpp"

namespace
{

using photobook::server_client::Album;
using photobook::tag_editor::BulkEditor;

QList<BulkEditor::Item> itemsOf(const QList<Album>& albums)
{
    QList<BulkEditor::Item> items;
    for (const Album& album : albums)
    {
        items.append({album.tags});
    }

    return items;
}

}  // namespace

namespace photobook::tag_editor
{

BulkAlbumEditor::BulkAlbumEditor(connection::Connection* connection,
                                 Namespaces* albumNamespaces,
                                 Namespaces* mediaNamespaces,
                                 QObject* parent)
    : BulkEditor(connection, albumNamespaces, TagSuggestions::Purpose::AlbumTags, parent)
    , m_mediaNamespaces(mediaNamespaces)
{
    connect(m_mediaNamespaces, &Namespaces::changed, this, [this]() { updateRows(); });
}

void BulkAlbumEditor::setAlbums(const QList<server_client::Album>& albums)
{
    m_albums = albums;
    setItems(itemsOf(albums));
}

bool BulkAlbumEditor::setSingleValue(const QString& namespaceName, const QString& typedName)
{
    if (namespaceName != ratingNamespace)
    {
        return BulkEditor::setSingleValue(namespaceName, typedName);
    }

    if (isBusy() || m_albums.isEmpty() || !(typedName.isEmpty() || ratings().contains(typedName)))
    {
        return false;
    }

    setNewRating(typedName);
    return true;
}

void BulkAlbumEditor::keepValue(const QString& namespaceName)
{
    if (namespaceName != ratingNamespace)
    {
        BulkEditor::keepValue(namespaceName);
    }
    else if (!isBusy())
    {
        setNewRating(std::nullopt);
    }
}

bool BulkAlbumEditor::hasChanges() const
{
    return m_newRating.has_value() || BulkEditor::hasChanges();
}

void BulkAlbumEditor::send(server_client::ServerClient& client, const server_client::TagChanges& changes)
{
    QStringList tags;
    for (const server_client::Album& album : std::as_const(m_albums))
    {
        tags.append(album.tag);
    }

    client.changeAlbums(tags, changes, m_newRating)
        .then(this, [this](const server_client::Result<QList<server_client::Album>>& answer) {
            if (!answer.has_value())
            {
                finishRefused(answer.error());
                return;
            }

            for (const server_client::Album& changed : *answer)
            {
                const auto shown = std::ranges::find(m_albums, changed.tag, &server_client::Album::tag);
                if (shown != m_albums.end())
                {
                    *shown = changed;
                }
            }

            finishApplied(itemsOf(m_albums));
            Q_EMIT albumsUpdated(*answer);
        });
}

QString BulkAlbumEditor::tooManyMessage() const
{
    return i18nc("@info %1 is the most albums, %2 how many are selected",
                 "At most %1 albums can be changed at once; %2 are selected.",
                 maximumItemCount,
                 itemCount());
}

QList<NamespaceRow> BulkAlbumEditor::firstRows() const
{
    return {{.namespaceName = ratingNamespace,
             .dropdown = true,
             .fixedValues = true,
             .keepable = true,
             .options = ratings(),
             .value = m_newRating.value_or(QString()),
             .noneText = i18nc("@item:inlistbox the rating of the album's strictest photo or video", "Automatic"),
             .changed = m_newRating.has_value()}};
}

void BulkAlbumEditor::changesDropped()
{
    m_newRating.reset();
}

QStringList BulkAlbumEditor::ratings() const
{
    const Namespaces::Info* info = m_mediaNamespaces->find(ratingNamespace);
    return info != nullptr ? info->allowedValues.value_or(QStringList()) : QStringList();
}

void BulkAlbumEditor::setNewRating(const std::optional<QString>& rating)
{
    m_newRating = rating;
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

}  // namespace photobook::tag_editor
