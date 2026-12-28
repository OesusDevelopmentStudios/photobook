/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QAbstractListModel>
#include <QList>
#include <QString>

#include "ApiTypes.hpp"
#include "Connection.hpp"

namespace photobook::library
{

// The variants of the item on screen that the user may see, itself included, as the server orders them: the first one
// stands for them all in the library. Empty for an item without others. What changes is told to the lists by
// regrouped().
class Variants : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentRow READ currentRow NOTIFY currentRowChanged)  // the item on screen; -1 without variants
    Q_PROPERTY(bool changing READ isChanging NOTIFY changingChanged)     // waiting for the server

public:
    enum Role
    {
        FileNameRole = Qt::UserRole + 1,
        ThumbnailUrlRole,  // loading it needs the login token
        IsVideoRole,
        DurationTextRole,  // as Library's
    };

    explicit Variants(connection::Connection* connection, QObject* parent = nullptr);

    // The item on screen; none for a local file. One of these variants stays among them; another item's are loaded.
    void setMedia(const std::optional<server_client::Media>& media);
    // The item on screen got or lost variants elsewhere, e.g. in the library
    void reload();
    // Matched by id, e.g. after its tags or its file changed
    void replaceMedia(const server_client::Media& media);

    // The user wants to see it: chosen() asks for it.
    Q_INVOKABLE void choose(int row);
    // For everyone; refused changes end in changeFailed().
    Q_INVOKABLE void putFirst(int row);
    Q_INVOKABLE void unlink(int row);
    // On the server (it needs the user's delete permission). The next one is chosen(), or the last one before it.
    void deleteCurrent();

    int count() const;
    int currentRow() const;
    bool isChanging() const;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void countChanged();
    void currentRowChanged();
    void changingChanged();
    void chosen(const server_client::Media& media);
    // These were variants of each other and are changed. Which of them a list shows now, it finds out by asking the
    // server for the variants of askWith: one of each group that is left.
    void regrouped(const QList<int>& mediaIds, const QList<int>& askWith);
    void changeFailed(const QString& message);
    void deleteFailed(const QString& message);

private:
    void load();
    void setVariants(const QList<server_client::Media>& variants);
    void setCurrentId(int mediaId);
    void setChanging(bool changing);
    // The client to ask, if the item in that row may be changed now
    server_client::ServerClient* startChange(int row);
    void takeOut(int mediaId);
    QList<int> ids() const;
    int rowOf(int mediaId) const;

    connection::Connection* m_connection;
    QList<server_client::Media> m_variants;
    int m_currentId = -1;   // also while its variants load
    int m_groupNumber = 0;  // answers about an older item's variants are ignored
    int m_currentRow = -1;
    bool m_changing = false;
};

}  // namespace photobook::library
