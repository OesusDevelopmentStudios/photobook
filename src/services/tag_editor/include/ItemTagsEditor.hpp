/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QStringList>

#include "ServerClient.hpp"
#include "TagChangesEditor.hpp"

namespace photobook::tag_editor
{

struct NamespaceRow;

// The tags of one item, for a tag pane. Shown: a row per namespace the item has tags in, in the server's order with
// meta last. Editing: a row per namespace users tag with. Changes are sent together with save(); one the server would
// refuse is refused at once, and the server checks again when saving.
class ItemTagsEditor : public TagChangesEditor
{
    Q_OBJECT

    Q_PROPERTY(bool canEdit READ canEdit NOTIFY itemChanged)
    Q_PROPERTY(bool editing READ isEditing NOTIFY editingChanged)

public:
    Q_INVOKABLE void startEditing();
    Q_INVOKABLE virtual void save() = 0;  // also adds what is typed and not added yet
    Q_INVOKABLE void cancel();

    bool setSingleValue(const QString& namespaceName, const QString& typedName) override;
    // For a tag the server added to the item: see TagEditor. False for other tags.
    Q_INVOKABLE virtual bool setKept(const QString& tag, bool kept);

    bool canEdit() const;
    bool isEditing() const;

Q_SIGNALS:
    void itemChanged();
    void editingChanged();

protected:
    ItemTagsEditor(connection::Connection* connection,
                   Namespaces* namespaces,
                   TagSuggestions::Purpose purpose,
                   QObject* parent);

    // The item as the server has it now; none: nothing to show. Ends editing; unsaved changes are dropped.
    void setItemTags(const std::optional<QStringList>& tags);

    // For save(): busy from then on. Nothing if there is nothing to send, or errorMessage says why not.
    server_client::ServerClient* startSaving();
    QStringList tagsAfter() const;  // the changes
    void changesMade() override;
    void updateRows() override;

    // What an item may have besides its tags
    virtual QList<NamespaceRow> firstRows() const;             // shown like namespaces, before them
    virtual int countOf(const QString& tag) const;             // of items with it; -1: not known
    virtual bool isAutomaticOnItem(const QString& tag) const;  // the server added it
    virtual bool isAutomatic(const QString& tag) const;        // and shows as such, after the changes
    virtual bool isBeingKept(const QString& tag) const;

private:
    bool mayChange() const override;
    bool hasTag(const QString& tag) const override;
    bool isHeld(const QString& tag) const override;
    bool addCheckedTag(const TagName& tag) override;
    void showItemTags();  // the rows while not editing
    void endEditing();

    connection::Connection* m_connection;
    std::optional<QStringList> m_tags;
    bool m_editing = false;
};

}  // namespace photobook::tag_editor
