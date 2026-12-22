/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "Connection.hpp"

namespace photobook::tag_editor
{

class Namespaces;

// The window for a new album: its name, its tag and its category. Nothing is made here: once the server has no album
// with the tag, confirmed() hands the details to an editor, which makes the album when its changes are sent.
class NewAlbumForm : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString name READ name WRITE setName NOTIFY changed)
    Q_PROPERTY(QString tag READ tag WRITE setTag NOTIFY changed)                 // follows the name until typed in
    Q_PROPERTY(QString category READ category WRITE setCategory NOTIFY changed)  // empty: none
    Q_PROPERTY(QStringList categories READ categories NOTIFY categoriesChanged)
    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    NewAlbumForm(connection::Connection* connection, Namespaces* albumNamespaces, QObject* parent = nullptr);

    // Empty again, with the name typed in an album field so far
    Q_INVOKABLE void start(const QString& typedName);
    // confirmed() unless the tag is invalid or an album has it already; errorMessage says why
    Q_INVOKABLE void confirm();

    QString name() const;
    void setName(const QString& name);
    QString tag() const;
    void setTag(const QString& tag);
    QString category() const;
    void setCategory(const QString& category);
    QStringList categories() const;  // those the admin allows, or else those in use
    bool isBusy() const;
    QString errorMessage() const;

Q_SIGNALS:
    void changed();
    void categoriesChanged();
    void busyChanged();
    void errorMessageChanged();
    // The tag as the server writes it
    void confirmed(const QString& tag, const QString& name, const QString& category);

private:
    void setBusy(bool busy);
    void setErrorMessage(const QString& message);

    connection::Connection* m_connection;
    Namespaces* m_albumNamespaces;
    QString m_name;
    QString m_tag;
    bool m_tagTyped = false;
    QString m_category;
    bool m_busy = false;
    QString m_errorMessage;
    int m_checkNumber = 0;  // answers for a window started again meanwhile are ignored
};

}  // namespace photobook::tag_editor
