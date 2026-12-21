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

// One album, for its overview: its name, tag and rating, and the tags of its own. While editing, the new ones are typed
// or chosen, and saved together with the tags, for everyone.
class AlbumEditor : public ItemTagsEditor
{
    Q_OBJECT

    // As the server has them; empty until loaded
    Q_PROPERTY(QString albumTag READ albumTag NOTIFY itemChanged)  // without "album:"
    Q_PROPERTY(QString albumName READ albumName NOTIFY itemChanged)
    Q_PROPERTY(QString rating READ rating NOTIFY itemChanged)               // also empty for an album without media
    Q_PROPERTY(bool ratingIsChosen READ ratingIsChosen NOTIFY itemChanged)  // else that of its strictest item

    Q_PROPERTY(QString newTag READ newTag WRITE setNewTag NOTIFY newDetailsChanged)
    Q_PROPERTY(QString newName READ newName WRITE setNewName NOTIFY newDetailsChanged)
    Q_PROPERTY(QString newRating READ newRating WRITE setNewRating NOTIFY newDetailsChanged)  // empty: not chosen
    Q_PROPERTY(QStringList ratings READ ratings NOTIFY ratingsChanged)  // those the user may give, most open first

public:
    // The albums' namespaces for the tags, the media's for the ratings
    AlbumEditor(connection::Connection* connection,
                Namespaces* albumNamespaces,
                Namespaces* mediaNamespaces,
                QObject* parent = nullptr);

    // Loads it; the one before goes at once, with unsaved changes. errorMessage says why it did not work.
    void openAlbum(const QString& tag);
    // The same album again, e.g. after its media changed, which may change its rating and year. Not while editing.
    void refresh();
    void save() override;

    QString albumTag() const;
    QString albumName() const;
    QString rating() const;
    bool ratingIsChosen() const;
    QString newTag() const;
    QString newName() const;
    QString newRating() const;
    void setNewTag(const QString& tag);
    void setNewName(const QString& name);
    void setNewRating(const QString& rating);
    QStringList ratings() const;
    bool hasChanges() const override;

Q_SIGNALS:
    void newDetailsChanged();
    void ratingsChanged();
    void saved(const QString& oldTag, const server_client::Album& album);

private:
    void load(const QString& tag);
    void setAlbum(const std::optional<server_client::Album>& album);
    void changesDropped() override;
    void setNewDetail(QString& detail, const QString& value);
    server_client::AlbumChanges changes() const;

    connection::Connection* m_connection;
    Namespaces* m_mediaNamespaces;
    std::optional<server_client::Album> m_album;
    QString m_newTag;
    QString m_newName;
    QString m_newRating;
    int m_loadNumber = 0;  // answers for an album left meanwhile are ignored
};

}  // namespace photobook::tag_editor
