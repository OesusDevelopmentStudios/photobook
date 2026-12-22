/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QList>
#include <QStringList>

#include "ApiTypes.hpp"
#include "Connection.hpp"
#include "TagRowsEditor.hpp"

namespace photobook::tag_editor
{

// The media selected in the library grid, laid out like the single-item editor; a tag only some of them have is not
// shown. Category and rating start at "keep as is". Changes are sent together with apply(), as one change for all
// media; they stay when the selection changes and apply to the media selected then.
class BulkTagEditor : public TagRowsEditor
{
    Q_OBJECT

    Q_PROPERTY(int mediaCount READ mediaCount NOTIFY mediaChanged)
    Q_PROPERTY(int maximumMediaCount READ maximumMediaCountForQml CONSTANT)

public:
    static constexpr int maximumMediaCount = 1000;  // the most the server changes at once

    BulkTagEditor(connection::Connection* connection, Namespaces* namespaces, QObject* parent = nullptr);

    // The changes so far stay.
    void setMedia(const QList<server_client::Media>& media);

    Q_INVOKABLE void apply();  // also adds what is typed and not added yet
    Q_INVOKABLE void clear();

    bool addTag(const QString& namespaceName, const QString& typedName) override;
    bool setSingleValue(const QString& namespaceName, const QString& typedName) override;
    void keepValue(const QString& namespaceName) override;  // "keep as is"
    bool removeTag(const QString& tag) override;            // from every item that has it
    bool restoreTag(const QString& tag) override;

    int mediaCount() const;
    bool hasChanges() const override;

Q_SIGNALS:
    void mediaChanged();
    void applied();
    void mediaUpdated(const server_client::Media& media);  // one of them, as the server has it now

private:
    int maximumMediaCountForQml() const;  // QML cannot read static members

    void sendChanges();  // once the new albums are made
    // In place of the changes so far
    void applyChanges(const QStringList& additions, const QStringList& removals);
    int countWith(const QString& tag) const;
    bool isHeldOnAll(const QString& tag) const;       // after the changes, on every selected item: isHeldByOwner()
    bool isAutomaticOnAll(const QString& tag) const;  // the server added it to every selected item
    void updateRows() override;
    void dropChanges();

    connection::Connection* m_connection;
    QList<server_client::Media> m_media;
    QStringList m_additions;  // as the server writes tags, e.g. "general:beach"
    QStringList m_removals;
};

}  // namespace photobook::tag_editor
