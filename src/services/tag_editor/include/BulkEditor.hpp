/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QList>
#include <QStringList>

#include "ApiTypes.hpp"
#include "Connection.hpp"
#include "TagChangesEditor.hpp"

namespace photobook::tag_editor
{

struct NamespaceRow;

// The items selected in a grid, laid out like the single-item editor; a tag only some of them have is not shown.
// Dropdowns start at "keep as is". Changes are sent together with apply(), as one change for all items; they stay when
// the selection changes and apply to the items selected then.
class BulkEditor : public TagChangesEditor
{
    Q_OBJECT

    Q_PROPERTY(int itemCount READ itemCount NOTIFY itemsChanged)
    Q_PROPERTY(int maximumItemCount READ maximumItemCountForQml CONSTANT)

public:
    static constexpr int maximumItemCount = server_client::maximumChangedItems;

    struct Item
    {
        QStringList tags;  // as the server writes them, e.g. "general:beach"
        QStringList automaticTags = {};
    };

    Q_INVOKABLE void apply();  // also adds what is typed and not added yet
    Q_INVOKABLE void clear();

    bool setSingleValue(const QString& namespaceName, const QString& typedName) override;

    int itemCount() const;

Q_SIGNALS:
    void itemsChanged();
    void applied();

protected:
    BulkEditor(connection::Connection* connection,
               Namespaces* namespaces,
               TagSuggestions::Purpose purpose,
               QObject* parent);

    void setItems(const QList<Item>& items);  // the changes so far stay

    // Sends the changes for all items, then calls one of the two below.
    virtual void send(server_client::ServerClient& client, const server_client::TagChanges& changes) = 0;
    void finishRefused(const server_client::ApiError& error);  // the changes stay, to fix and apply again
    void finishApplied(const QList<Item>& items);              // the items as the server has them now
    virtual QString tooManyMessage() const = 0;                // more than maximumItemCount are selected

    virtual QList<NamespaceRow> firstRows() const;  // for what is no tag of the items

    void updateRows() override;

private:
    int maximumItemCountForQml() const;  // QML cannot read static members

    void sendChanges();  // once the new albums are made
    bool mayChange() const override;
    bool hasTag(const QString& tag) const override;
    bool isHeld(const QString& tag) const override;
    bool addCheckedTag(const TagName& tag) override;
    int countWith(const QString& tag) const;
    bool isAutomaticOnAll(const QString& tag) const;  // the server added it to every selected item
    void startOver();                                 // without changes

    connection::Connection* m_connection;
    QList<Item> m_items;
};

}  // namespace photobook::tag_editor
