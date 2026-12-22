/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QCache>
#include <QHash>
#include <QStringList>

#include "ApiTypes.hpp"
#include "Connection.hpp"
#include "ItemTagsEditor.hpp"

namespace photobook::tag_editor
{

// The library item on screen, for the viewer's tag pane: each tag with its media count, and marked if the server added
// it.
class TagEditor : public ItemTagsEditor
{
    Q_OBJECT

public:
    TagEditor(connection::Connection* connection, Namespaces* namespaces, QObject* parent = nullptr);

    // None for e.g. a local file. Ends editing; unsaved changes are dropped.
    void setMedia(const std::optional<server_client::Media>& media);

    void save() override;
    // Kept, an automatic tag of the item loses its mark and is the user's once saved; a removed one comes back. A
    // copyright tag then stays when the tags of its owner go. False for other tags.
    bool setKept(const QString& tag, bool kept) override;
    bool hasChanges() const override;

Q_SIGNALS:
    void saved(const server_client::Media& media);  // as the server answered: its tags are now the item's

private:
    void sendChanges(int mediaId);
    int countOf(const QString& tag) const override;
    bool isAutomaticOnItem(const QString& tag) const override;
    bool isAutomatic(const QString& tag) const override;  // not once kept
    bool isBeingKept(const QString& tag) const override;
    void changesMade(const QStringList& tagsAfter) override;  // a kept tag they take off goes
    void changesDropped() override;
    void loadCounts(int mediaId);

    connection::Connection* m_connection;
    std::optional<server_client::Media> m_media;
    QStringList m_kept;  // automatic tags of the item the user keeps; sent with the additions
    QCache<int, QHash<QString, int>> m_counts{500};  // by media id: each tag's media count, e.g. stepping back
};

}  // namespace photobook::tag_editor
