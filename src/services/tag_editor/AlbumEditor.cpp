/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "AlbumEditor.hpp"

#include <KLocalizedString>

#include "ErrorMessages.hpp"
#include "Namespaces.hpp"
#include "hlp/TagNames.hpp"
#include "impl/NamespaceRows.hpp"

namespace photobook::tag_editor
{

AlbumEditor::AlbumEditor(connection::Connection* connection,
                         Namespaces* albumNamespaces,
                         Namespaces* mediaNamespaces,
                         QObject* parent)
    : ItemTagsEditor(connection, albumNamespaces, TagSuggestions::Purpose::AddingToAlbum, parent)
    , m_connection(connection)
    , m_mediaNamespaces(mediaNamespaces)
{
    connect(m_mediaNamespaces, &Namespaces::changed, this, [this]() { updateRows(); });
    connect(this, &AlbumEditor::editingChanged, this, [this]() {
        if (!isEditing() && m_outdated)
        {
            refresh();
        }
    });
    connect(m_connection, &connection::Connection::stateChanged, this, [this]() {
        if (m_connection->state() != connection::Connection::State::LoggedIn)
        {
            ++m_loadNumber;
            setAlbum(std::nullopt);
        }
    });
}

void AlbumEditor::openAlbum(const QString& tag)
{
    setAlbum(std::nullopt);
    setErrorMessage({});
    load(tag);
}

void AlbumEditor::refresh()
{
    m_outdated = isEditing();
    if (m_album.has_value() && !m_outdated)
    {
        load(m_album->tag);
    }
}

void AlbumEditor::load(const QString& tag)
{
    const int loadNumber = ++m_loadNumber;
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        return;
    }

    client->album(tag).then(this, [this, loadNumber](const server_client::Result<server_client::Album>& answer) {
        if (loadNumber != m_loadNumber || isEditing())  // editing: begun while it was refreshed
        {
            return;
        }

        if (!answer.has_value())
        {
            if (m_album.has_value() && answer.error().code != QLatin1String("not_found"))
            {
                return;  // refreshed in vain: as it was
            }

            setAlbum(std::nullopt);
            setErrorMessage(server_client::describeError(answer.error()));
            return;
        }

        setAlbum(*answer);
    });
}

void AlbumEditor::save()
{
    server_client::ServerClient* client = startSaving();
    if (client == nullptr)
    {
        return;
    }

    const QString oldTag = m_album->tag;
    client->changeAlbum(oldTag, changes())
        .then(this,
              [this, oldTag, typedTag = m_newTag.trimmed(), loadNumber = m_loadNumber](
                  const server_client::Result<server_client::Album>& answer) {
                  setBusy(false);
                  const bool stillOpen = loadNumber == m_loadNumber;
                  if (!answer.has_value())
                  {
                      if (stillOpen)  // the changes stay, to fix and save again
                      {
                          setErrorMessage(answer.error().code == QLatin1String("album_exists")
                                              ? i18nc("@info %1 is an album's name",
                                                      "There is an album called “%1” already.",
                                                      typedTag)
                                              : server_client::describeError(answer.error()));
                      }

                      return;
                  }

                  if (stillOpen)
                  {
                      setAlbum(*answer);
                  }

                  Q_EMIT saved(oldTag, *answer);
              });
}

QString AlbumEditor::albumTag() const
{
    return m_album.has_value() ? m_album->tag : QString();
}

QString AlbumEditor::albumName() const
{
    return m_album.has_value() ? m_album->name : QString();
}

QString AlbumEditor::rating() const
{
    return m_album.has_value() ? m_album->rating : QString();
}

bool AlbumEditor::ratingIsChosen() const
{
    return m_album.has_value() && m_album->ratingIsChosen;
}

QString AlbumEditor::newTag() const
{
    return m_newTag;
}

QString AlbumEditor::newName() const
{
    return m_newName;
}

void AlbumEditor::setNewTag(const QString& tag)
{
    setNewDetail(m_newTag, tag);
}

void AlbumEditor::setNewName(const QString& name)
{
    setNewDetail(m_newName, name);
}

bool AlbumEditor::setSingleValue(const QString& namespaceName, const QString& typedName)
{
    if (namespaceName != ratingNamespace)
    {
        return ItemTagsEditor::setSingleValue(namespaceName, typedName);
    }

    if (!isEditing() || isBusy() || !(typedName.isEmpty() || ratings().contains(typedName)))
    {
        return false;
    }

    setNewDetail(m_newRating, typedName);
    updateRows();
    return true;
}

QList<NamespaceRow> AlbumEditor::firstRows() const
{
    QList<NamespaceRow> rows;
    if (!isEditing())
    {
        rows.append({.namespaceName = albumNamespace,
                     .tags = {tagEntry({albumNamespace, albumTag(), {}}, Change::Kept)},
                     .editable = false});
        if (!rating().isEmpty())
        {
            const bool automatic = !ratingIsChosen();
            rows.append({.namespaceName = ratingNamespace,
                         .tags = {tagEntry({ratingNamespace, rating(), {}}, Change::Kept, -1, automatic)},
                         .editable = false});
        }

        return rows;
    }

    rows.append({.namespaceName = ratingNamespace,
                 .dropdown = true,
                 .fixedValues = true,
                 .options = ratings(),
                 .value = m_newRating,
                 .noneText = i18nc("@item:inlistbox the rating of the album's strictest photo or video", "Automatic"),
                 .changed = m_newRating != (ratingIsChosen() ? rating() : QString())});
    return rows;
}

QStringList AlbumEditor::ratings() const
{
    const Namespaces::Info* info = m_mediaNamespaces->find(ratingNamespace);
    return info != nullptr ? info->allowedValues.value_or(QStringList()) : QStringList();
}

bool AlbumEditor::hasChanges() const
{
    if (!m_album.has_value())
    {
        return false;
    }

    const server_client::AlbumChanges details = changes();
    return ItemTagsEditor::hasChanges() || details.tag.has_value() || details.name.has_value() ||
           details.rating.has_value();
}

void AlbumEditor::setAlbum(const std::optional<server_client::Album>& album)
{
    m_album = album;
    changesDropped();
    setItemTags(m_album.has_value() ? std::optional(m_album->tags) : std::nullopt);
}

void AlbumEditor::changesDropped()
{
    m_newTag = albumTag();
    m_newName = albumName();
    m_newRating = ratingIsChosen() ? rating() : QString();
    Q_EMIT newDetailsChanged();
}

void AlbumEditor::setNewDetail(QString& detail, const QString& value)
{
    if (!isEditing() || isBusy() || value == detail)
    {
        return;
    }

    detail = value;
    setErrorMessage({});
    Q_EMIT newDetailsChanged();
    announceHasChanges();
}

server_client::AlbumChanges AlbumEditor::changes() const
{
    server_client::AlbumChanges changes{.tags = {additions(), removals()}};
    // Written as the server writes it, the same tag is no change; a tag it would refuse is left to the server.
    const std::expected<TagName, QString> typedTag = tagFromTypedName(albumNamespace, m_newTag);
    if (!typedTag.has_value() || typedTag->nameWithOwner() != m_album->tag)
    {
        changes.tag = m_newTag.trimmed();
    }

    if (m_newName.trimmed() != m_album->name)
    {
        changes.name = m_newName.trimmed();
    }

    if (m_newRating != (m_album->ratingIsChosen ? m_album->rating : QString()))
    {
        changes.rating = m_newRating;
    }

    return changes;
}

}  // namespace photobook::tag_editor
