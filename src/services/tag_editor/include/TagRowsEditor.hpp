/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <QAbstractListModel>
#include <QFuture>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>

#include "ApiTypes.hpp"
#include "Connection.hpp"
#include "TagSuggestions.hpp"

namespace photobook::tag_editor
{

class Namespaces;
class NamespaceRows;
struct TagName;

// What an edit view's rows use, the same for one item and for many: a row per namespace, with its dropdown
// or its tags and add field. The QML parts of a row work with any editor. Each editor lays out its own rows.
class TagRowsEditor : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)  // sending the changes: no more changes meanwhile
    Q_PROPERTY(bool hasChanges READ hasChanges NOTIFY hasChangesChanged)
    Q_PROPERTY(QAbstractListModel* namespaceRows READ namespaceRows CONSTANT)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(photobook::tag_editor::TagSuggestions* suggestions READ suggestions CONSTANT)

public:
    enum class Change
    {
        Kept,
        Added,
        Removed,  // also a tag that an added one replaces in a single-value namespace
    };
    Q_ENUM(Change)

    TagRowsEditor(connection::Connection* connection,
                  Namespaces* namespaces,
                  QObject* parent = nullptr,
                  TagSuggestions::Purpose purpose = TagSuggestions::Purpose::Adding);
    ~TagRowsEditor() override;

    // A name typed in a namespace's row, e.g. "Sample Artist" for author. False if refused; errorMessage says why.
    Q_INVOKABLE virtual bool addTag(const QString& namespaceName, const QString& typedName) = 0;
    // For category or rating: this value after the changes; empty: none.
    Q_INVOKABLE virtual bool setSingleValue(const QString& namespaceName, const QString& typedName) = 0;
    Q_INVOKABLE virtual void keepValue(const QString& namespaceName) = 0;  // no change to that namespace
    // A tag as the server writes it, e.g. "general:summer": an added one is dropped, another marked removed.
    Q_INVOKABLE virtual bool removeTag(const QString& tag) = 0;
    Q_INVOKABLE virtual bool restoreTag(const QString& tag) = 0;  // a removed one is kept after all

    // An album to be made just before the changes are sent, its tag added now; the details as NewAlbumForm gives
    // them, the tag as the server writes it. False if the tag cannot be added; errorMessage says why.
    Q_INVOKABLE bool addNewAlbum(const QString& tag, const QString& name, const QString& category);

    // What is typed in a namespace's field and not added yet. It counts as a change, and is added when the
    // changes are sent. The suggestions follow the field typed in last.
    Q_INVOKABLE void setTypedName(const QString& namespaceName, const QString& text);
    Q_INVOKABLE QString typedName(const QString& namespaceName) const;

    virtual bool hasChanges() const = 0;
    bool isBusy() const;
    QAbstractListModel* namespaceRows() const;
    QString errorMessage() const;
    TagSuggestions* suggestions() const;

Q_SIGNALS:
    void busyChanged();
    void hasChangesChanged();
    void errorMessageChanged();
    void typedNamesChanged();

protected:
    virtual void updateRows() = 0;  // also called when the server's namespaces have arrived

    Namespaces& namespaces() const;
    NamespaceRows& rowsModel() const;
    void setBusy(bool busy);
    void setErrorMessage(const QString& message);  // empty: none

    // The tag typed for a namespace; nothing if it is invalid or not allowed there, and errorMessage says why.
    std::optional<TagName> checkedTag(const QString& namespaceName, const QString& typedName);

    bool hasTypedNames() const;  // anything but spaces
    // Adds what is typed in each field, with addTag(); stops at the first that is refused, which stays typed.
    bool addTypedNames();
    void forgetTypedName(const QString& namespaceName);  // it was added: its field empties
    void clearTypedNames();
    // Tells of hasChanges only when it changes; call after anything that may change it.
    void announceHasChanges();

    // For a media tag about to be added: only an album that exists, or one addNewAlbum() is to make, may be added.
    // Of one not known yet the server is asked, and addTag() is called again once it has answered that the album
    // exists, unless the namespace's typed text changed meanwhile; else errorMessage says there is none. Any other
    // tag may be added at once.
    bool mayAddNow(const TagName& tag, const QString& typedName);
    // Once the album asked about is added, e.g. to save after all; busy until then. Dropped if it is not added.
    void continueOnceAdded(std::function<void()> next);
    bool isCheckingAlbum() const;
    // Those of addNewAlbum() whose tags are among the additions, one after another; the first refusal ends it.
    QFuture<server_client::Result<void>> createNewAlbums(const QStringList& additions);
    void forgetNewAlbumsNotIn(const QStringList& additions);  // their tags went again
    void forgetAlbums();                                      // editing ended

private:
    void checkAlbum(const TagName& tag, const QString& typedName);

    connection::Connection* m_connection;
    std::unique_ptr<TagSuggestions> m_suggestions;
    Namespaces* m_namespaces;  // shared with the other editors
    std::unique_ptr<NamespaceRows> m_rows;
    QString m_errorMessage;
    bool m_busy = false;
    QHash<QString, QString> m_typedNames;  // by namespace
    bool m_hadChanges = false;
    QHash<QString, server_client::NewAlbum> m_newAlbums;  // by tag, as the server writes it
    QSet<QString> m_knownAlbums;                          // tags of albums the server said exist
    int m_albumCheckNumber = 0;                           // answers to older checks are ignored
    bool m_checkingAlbum = false;
    std::function<void()> m_onceAdded;
};

}  // namespace photobook::tag_editor
