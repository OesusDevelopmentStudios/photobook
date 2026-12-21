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
#include "TagRowsEditor.hpp"

namespace photobook::tag_editor
{

// The tags of the library item on screen, for the viewer's tag pane. Shown: a row per namespace the item has tags in,
// in the server's order with meta last, each tag with its media count. Editing: a row per namespace users tag with.
// Changes are sent together with save(); one the server would refuse is refused at once, and the server checks again
// when saving.
class TagEditor : public TagRowsEditor
{
    Q_OBJECT

    Q_PROPERTY(bool canEdit READ canEdit NOTIFY imageChanged)
    Q_PROPERTY(bool editing READ isEditing NOTIFY editingChanged)

public:
    TagEditor(connection::Connection* connection, Namespaces* namespaces, QObject* parent = nullptr);

    // None for e.g. a local file. Ends editing; unsaved changes are dropped.
    void setMedia(const std::optional<server_client::Media>& media);

    Q_INVOKABLE void startEditing();
    Q_INVOKABLE void save();  // also adds what is typed and not added yet
    Q_INVOKABLE void cancel();

    bool addTag(const QString& namespaceName, const QString& typedName) override;
    bool setSingleValue(const QString& namespaceName, const QString& typedName) override;
    void keepValue(const QString& namespaceName) override;  // the item's own value again
    bool removeTag(const QString& tag) override;
    bool restoreTag(const QString& tag) override;
    // Kept, an automatic tag of the item loses its mark and is the user's once saved; a removed one comes back. A
    // copyright tag then stays when the tags of its owner go. False for other tags.
    Q_INVOKABLE bool setKept(const QString& tag, bool kept);

    bool canEdit() const;
    bool isEditing() const;
    bool hasChanges() const override;

Q_SIGNALS:
    void imageChanged();
    void editingChanged();
    void saved(const server_client::Media& media);  // as the server answered: its tags are now the item's

private:
    // In place of the changes so far
    void applyChanges(const QStringList& additions, const QStringList& removals);  // a kept tag they take off goes
    QStringList tagsAfter(const QStringList& additions, const QStringList& removals) const;
    bool isHeld(const QString& tag) const;  // after the changes: isHeldByOwner()
    void updateRows() override;
    void showImageTags();                        // the rows while not editing
    bool isAutomatic(const QString& tag) const;  // with an item shown: the server added it, and it is not kept
    void loadCounts(int mediaId);
    void endEditing();

    connection::Connection* m_connection;
    std::optional<server_client::Media> m_media;
    bool m_editing = false;
    QStringList m_additions;  // as the server writes tags, e.g. "general:beach"
    QStringList m_removals;
    QStringList m_kept;  // automatic tags of the item the user keeps; sent with the additions
    QCache<int, QHash<QString, int>> m_counts{500};  // by media id: each tag's media count, e.g. stepping back
};

}  // namespace photobook::tag_editor
