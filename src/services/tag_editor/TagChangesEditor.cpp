/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "TagChangesEditor.hpp"

#include "Namespaces.hpp"
#include "hlp/TagNames.hpp"

namespace photobook::tag_editor
{

bool TagChangesEditor::addTag(const QString& namespaceName, const QString& typedName)
{
    if (!mayChange())
    {
        return false;
    }

    const std::optional<TagName> tag = checkedTag(namespaceName, typedName);
    if (!tag.has_value())
    {
        return false;
    }

    // An album some of the items are in exists.
    const QString text = tag->text();
    const bool known = hasTag(text) || m_additions.contains(text) || m_removals.contains(text);
    if ((!known && !mayAddNow(*tag, typedName)) || !addCheckedTag(*tag))
    {
        return false;
    }

    forgetTypedName(namespaceName);
    return true;
}

void TagChangesEditor::keepValue(const QString& namespaceName)
{
    if (mayChange())
    {
        applyChanges(withoutNamespace(namespaceName, m_additions), withoutNamespace(namespaceName, m_removals));
    }
}

bool TagChangesEditor::removeTag(const QString& tag)
{
    if (!mayChange())
    {
        return false;
    }

    if (m_additions.contains(tag))
    {
        QStringList additions = m_additions;
        additions.removeAll(tag);
        applyChanges(additions, m_removals);
        return true;
    }

    if (hasTag(tag) && !m_removals.contains(tag) && !isHeld(tag))
    {
        applyChanges(m_additions, m_removals + QStringList{tag});
        return true;
    }

    return false;
}

bool TagChangesEditor::restoreTag(const QString& tag)
{
    // Of many items, a removal stays when others are selected, also if none of those has the tag.
    if (!mayChange() || !(hasTag(tag) || m_removals.contains(tag)))
    {
        return false;
    }

    QStringList removals = m_removals;
    removals.removeAll(tag);

    // A tag replaced by an addition in a single-value namespace comes back when that addition goes.
    const QString namespaceName = tagFromServer(tag).namespaceName;
    applyChanges(isSingleValue(namespaceName) ? withoutNamespace(namespaceName, m_additions) : m_additions, removals);
    return true;
}

bool TagChangesEditor::hasChanges() const
{
    return !m_additions.isEmpty() || !m_removals.isEmpty() || hasTypedNames();
}

const QStringList& TagChangesEditor::additions() const
{
    return m_additions;
}

const QStringList& TagChangesEditor::removals() const
{
    return m_removals;
}

void TagChangesEditor::applyChanges(const QStringList& additions, const QStringList& removals)
{
    m_additions = additions;
    m_removals = removals;
    forgetNewAlbumsNotIn(m_additions);
    changesMade();
    setErrorMessage({});
    updateRows();
    announceHasChanges();
}

void TagChangesEditor::addNewTag(const TagName& tag)
{
    // In a single-value namespace the newest addition wins, as on the server.
    const QStringList others =
        isSingleValue(tag.namespaceName) ? withoutNamespace(tag.namespaceName, m_additions) : m_additions;
    applyChanges(others + QStringList{tag.text()}, m_removals);
}

void TagChangesEditor::dropChanges()
{
    m_additions.clear();
    m_removals.clear();
    changesDropped();
    forgetAlbums();
    clearTypedNames();
}

void TagChangesEditor::changesMade() {}

void TagChangesEditor::changesDropped() {}

bool TagChangesEditor::isSingleValue(const QString& namespaceName) const
{
    return namespaces().singleValueNames().contains(namespaceName);
}

}  // namespace photobook::tag_editor
