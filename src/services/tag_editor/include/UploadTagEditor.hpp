/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <functional>
#include <optional>

#include <QStringList>

#include "Connection.hpp"
#include "TagRowsEditor.hpp"

namespace photobook::tag_editor
{

// The tags of an upload, given to every file of it, laid out like the tag editors: a row per namespace, category
// and rating as a dropdown starting at "–". A tag that is invalid or not allowed in its namespace is refused at once,
// with the reason; the server decides the rest.
class UploadTagEditor : public TagRowsEditor
{
    Q_OBJECT

public:
    UploadTagEditor(connection::Connection* connection, Namespaces* namespaces, QObject* parent = nullptr);

    Q_INVOKABLE void load();
    Q_INVOKABLE void clear();

    // The tags to send, with what is typed and not added yet; nothing if one of those is refused, or is an album the
    // server is asked about.
    std::optional<QStringList> tagsToUpload();
    // Those tags once the new albums among them are made, for then; nothing happens if a tag is refused or an album
    // cannot be made, and errorMessage says why. A typed album the server is asked about first.
    void prepareUpload(std::function<void(const QStringList& tags)> then);
    using TagRowsEditor::setBusy;  // while uploading: the tags stay as they are

    bool addTag(const QString& namespaceName, const QString& typedName) override;
    bool setSingleValue(const QString& namespaceName, const QString& typedName) override;  // empty: none
    void keepValue(const QString& namespaceName) override;  // none: new files have nothing to keep
    bool removeTag(const QString& tag) override;
    bool restoreTag(const QString& tag) override;  // nothing to restore: there are no tags before

    bool hasChanges() const override;  // any tags chosen or typed

private:
    // In place of the tags so far
    void applyChanges(const QStringList& tags);
    void updateRows() override;

    QStringList m_tags;  // as the server writes tags, e.g. "general:beach"
};

}  // namespace photobook::tag_editor
