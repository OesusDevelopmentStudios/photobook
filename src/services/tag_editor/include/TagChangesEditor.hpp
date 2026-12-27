/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QStringList>

#include "TagRowsEditor.hpp"

namespace photobook::tag_editor
{

// Changes tags that are on the server already, of one item or of many: what to add and what to remove, sent together
// later. The rules for both are here; the editors know the items and lay out the rows.
class TagChangesEditor : public TagRowsEditor
{
    Q_OBJECT

public:
    bool addTag(const QString& namespaceName, const QString& typedName) override;
    void keepValue(const QString& namespaceName) override;
    bool removeTag(const QString& tag) override;
    bool restoreTag(const QString& tag) override;

    bool hasChanges() const override;

protected:
    using TagRowsEditor::TagRowsEditor;

    const QStringList& additions() const;  // as the server writes tags, e.g. "general:beach"
    const QStringList& removals() const;
    // In place of the changes so far
    void applyChanges(const QStringList& additions, const QStringList& removals);
    void addNewTag(const TagName& tag);  // one that is neither there nor added
    // With what is typed; the rows are left to the caller.
    void dropChanges();

    virtual bool mayChange() const = 0;                 // there is something to change, and nothing is being sent
    virtual bool hasTag(const QString& tag) const = 0;  // before the changes; of many items: at least one has it
    virtual bool isHeld(const QString& tag) const = 0;  // after the changes, on every item: isHeldByOwner()
    // For addTag(), once the tag may be added. False if it is not; errorMessage says why.
    virtual bool addCheckedTag(const TagName& tag) = 0;

    // For what else depends on the changes, or is changed with them
    virtual void changesMade();     // the rows are updated after it
    virtual void changesDropped();  // also once sent

private:
    bool isSingleValue(const QString& namespaceName) const;

    QStringList m_additions;
    QStringList m_removals;
};

}  // namespace photobook::tag_editor
