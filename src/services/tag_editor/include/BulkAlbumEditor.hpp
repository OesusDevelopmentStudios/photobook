/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QList>
#include <QStringList>

#include "ApiTypes.hpp"
#include "BulkEditor.hpp"

namespace photobook::tag_editor
{

// The albums selected in an album tab's grid: their own tags and their rating, for everyone. The rating comes first, as
// in AlbumEditor, and always starts at "keep as is".
class BulkAlbumEditor : public BulkEditor
{
    Q_OBJECT

public:
    // The albums' namespaces for the tags, the media's for the ratings
    BulkAlbumEditor(connection::Connection* connection,
                    Namespaces* albumNamespaces,
                    Namespaces* mediaNamespaces,
                    QObject* parent = nullptr);

    // The changes so far stay.
    void setAlbums(const QList<server_client::Album>& albums);

    // Also for "rating"; empty: for each album, that of its strictest media
    bool setSingleValue(const QString& namespaceName, const QString& typedName) override;
    void keepValue(const QString& namespaceName) override;

    bool hasChanges() const override;

Q_SIGNALS:
    void albumsUpdated(const QList<server_client::Album>& albums);  // as the server has them now

private:
    void send(server_client::ServerClient& client, const server_client::TagChanges& changes) override;
    QString tooManyMessage() const override;
    QList<NamespaceRow> firstRows() const override;
    void changesDropped() override;
    QStringList ratings() const;  // those the user may give, the most open first
    void setNewRating(const std::optional<QString>& rating);

    Namespaces* m_mediaNamespaces;
    QList<server_client::Album> m_albums;
    std::optional<QString> m_newRating;  // nothing: kept as is; empty: automatic
};

}  // namespace photobook::tag_editor
