/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QStringList>

#include "ApiTypes.hpp"
#include "Connection.hpp"
#include "ItemTagsEditor.hpp"

namespace photobook::tag_editor
{

// One album, for its overview: its name, tag and rating, and the tags of its own. The tag and the rating are shown as a
// photo's are, before the album's tags. While editing, the name and the tag are typed, and all is saved together, for
// everyone.
class AlbumEditor : public ItemTagsEditor
{
    Q_OBJECT

    // As the server has them; empty until loaded
    Q_PROPERTY(QString albumTag READ albumTag NOTIFY itemChanged)  // without "album:"
    Q_PROPERTY(QString albumName READ albumName NOTIFY itemChanged)

    Q_PROPERTY(QString newTag READ newTag WRITE setNewTag NOTIFY newDetailsChanged)
    Q_PROPERTY(QString newName READ newName WRITE setNewName NOTIFY newDetailsChanged)

public:
    // The albums' namespaces for the tags, the media's for the ratings
    AlbumEditor(connection::Connection* connection,
                Namespaces* albumNamespaces,
                Namespaces* mediaNamespaces,
                QObject* parent = nullptr);

    // Loads it; the one before goes at once, with unsaved changes. errorMessage says why it did not work.
    void openAlbum(const QString& tag);
    // The same album again, e.g. after its media changed, which may change its rating and year. While editing,
    // once that has ended.
    void refresh();
    void save() override;

    // Also for "rating"; empty: that of the album's strictest media
    bool setSingleValue(const QString& namespaceName, const QString& typedName) override;

    QString albumTag() const;
    QString albumName() const;
    QString rating() const;       // who may see it; empty for an empty album nobody rated
    bool ratingIsChosen() const;  // else that of its strictest media
    QString newTag() const;
    QString newName() const;
    void setNewTag(const QString& tag);
    void setNewName(const QString& name);
    bool hasChanges() const override;

Q_SIGNALS:
    void newDetailsChanged();
    void saved(const QString& oldTag, const server_client::Album& album);

private:
    void load(const QString& tag);
    void setAlbum(const std::optional<server_client::Album>& album);
    QList<NamespaceRow> firstRows() const override;
    void changesDropped() override;
    QStringList ratings() const;  // those the user may give, the most open first
    void setNewDetail(QString& detail, const QString& value);
    server_client::AlbumChanges changes() const;

    connection::Connection* m_connection;
    Namespaces* m_mediaNamespaces;
    std::optional<server_client::Album> m_album;
    QString m_newTag;
    QString m_newName;
    QString m_newRating;      // empty: not chosen
    bool m_outdated = false;  // refresh() came while editing
    int m_loadNumber = 0;     // answers for an album left meanwhile are ignored
};

}  // namespace photobook::tag_editor
