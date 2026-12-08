/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>
#include <optional>

#include <QAbstractListModel>
#include <QCache>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>

#include "ApiTypes.hpp"
#include "Connection.hpp"
#include "TagRowsEditor.hpp"
#include "TagSuggestions.hpp"

namespace photobook::tag_editor
{

class Namespaces;
class NamespaceRows;

// The tags of the library item on screen, for the viewer's tag pane. Shown: a row per namespace the item has tags in,
// in the server's order with meta last, each tag with its media count. Editing: a row per namespace users tag with.
// Changes are sent together with save(); one the server would refuse is refused at once, and the server checks again
// when saving.
class TagEditor : public TagRowsEditor
{
    Q_OBJECT

    Q_PROPERTY(bool canEdit READ canEdit NOTIFY imageChanged)
    Q_PROPERTY(bool editing READ isEditing NOTIFY editingChanged)
    Q_PROPERTY(bool saving READ isSaving NOTIFY savingChanged)

public:
    explicit TagEditor(connection::Connection* connection, QObject* parent = nullptr);
    ~TagEditor() override;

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

    bool canEdit() const;
    bool isEditing() const;
    bool isSaving() const;
    bool isBusy() const override;
    bool hasChanges() const override;
    QAbstractListModel* namespaceRows() const override;  // each tag also has its "count"; -1 until known
    QString errorMessage() const override;
    TagSuggestions* suggestions() const override;

Q_SIGNALS:
    void imageChanged();
    void editingChanged();
    void savingChanged();
    void saved(const server_client::Media& media);  // as the server answered: its tags are now the item's

private:
    // Applies the change if the server would allow the item's tags after it; otherwise says why.
    void applyChanges(const QStringList& additions, const QStringList& removals);
    QStringList tagsAfter(const QStringList& additions, const QStringList& removals) const;
    void updateRows();
    void showImageTags();  // the rows while not editing
    void loadCounts(int mediaId);
    void endEditing();
    void setSaving(bool saving);
    void setErrorMessage(const QString& message);

    connection::Connection* m_connection;
    std::unique_ptr<TagSuggestions> m_suggestions;
    std::unique_ptr<Namespaces> m_namespaces;
    std::unique_ptr<NamespaceRows> m_rows;
    std::optional<server_client::Media> m_media;
    bool m_editing = false;
    bool m_saving = false;
    QStringList m_additions;  // as the server writes tags, e.g. "general:beach"
    QStringList m_removals;
    QString m_errorMessage;
    QCache<int, QHash<QString, int>> m_counts{500};  // by media id: each tag's media count, e.g. stepping back
};

}  // namespace photobook::tag_editor
