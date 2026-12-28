/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <chrono>

#include <QAbstractListModel>
#include <QList>
#include <QStringList>
#include <QTimer>

#include "ApiTypes.hpp"
#include "Connection.hpp"

namespace photobook::tag_editor
{

// Tags that start with what the user is typing, most used first, for the list under a tag field. The server
// is asked once typing pauses, not at every key, and never suggests the user's restricted tags. After a name and '@',
// "hero@st": for adding, the name with each owner starting so, which may be a new tag and has no count; for a search,
// the tags there are.
class TagSuggestions : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(QString namespaceName READ namespaceName WRITE setNamespaceName NOTIFY namespaceNameChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role
    {
        TagRole = Qt::UserRole + 1,  // e.g. "author:sample_artist", "character:hero@sample_studio"
        NameRole,                    // without the namespace, as typed: e.g. "sample_artist", "hero@sample_studio"
        OwnerRole,                   // e.g. "sample_studio"; empty if none
        MediaCountRole,              // -1: not known
    };

    enum class Purpose
    {
        Adding,     // to a photo or video
        AlbumTags,  // the albums' own tags, which have no owners: to add to an album, or to search albums
        Searching,  // only tags that find something
    };

    static constexpr int maximumCount = 10;
    static constexpr std::chrono::milliseconds typingPause{250};

    explicit TagSuggestions(connection::Connection* connection,
                            Purpose purpose = Purpose::Adding,
                            QObject* parent = nullptr);

    void setTypedText(const QString& text);  // empty: no suggestions, at once

    // Empty: tags in any namespace
    QString namespaceName() const;
    void setNamespaceName(const QString& namespaceName);

    // Tags not to suggest, e.g. those the item already has ("general:summer")
    void setExcludedTags(const QStringList& tags);

    int count() const;
    Q_INVOKABLE QString nameAt(int row) const;  // without the namespace; empty for a row that is not there
    Q_INVOKABLE QString tagAt(int row) const;   // with the namespace, e.g. "rating:private"; empty likewise
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void namespaceNameChanged();
    void countChanged();

private:
    void askServer();
    void askForOwners(server_client::ServerClient* client, qsizetype separator);
    void setSuggestions(const QList<server_client::TagCount>& suggestions);

    connection::Connection* m_connection;
    Purpose m_purpose;
    QTimer m_typingPause;
    QString m_typedText;
    QString m_namespaceName;
    QStringList m_excludedTags;
    QList<server_client::TagCount> m_suggestions;
    int m_askNumber = 0;  // answers to older typing are ignored
};

}  // namespace photobook::tag_editor
