/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QStringList>

#include "Connection.hpp"

namespace photobook::tag_editor
{

// The server's namespaces, of the media's tags or of the albums' own, as editing tags needs them: which hold one tag,
// which have a dropdown and what it offers. One list for all who need it, read at each login. The built-in ones are
// known before it has arrived.
class Namespaces : public QObject
{
    Q_OBJECT

public:
    struct Info
    {
        QString name;
        bool singleValue = false;
        bool builtin = false;
        std::optional<QStringList> allowedValues;  // nothing: any name
        bool userEditable = true;                  // false: the server alone sets its tags, e.g. meta

        bool hasDropdown() const;  // the built-in one-tag namespaces; custom ones have an add field
    };

    enum class Kind
    {
        Media,
        Albums,
    };

    explicit Namespaces(connection::Connection* connection, Kind kind = Kind::Media, QObject* parent = nullptr);

    // Reads the server's list again, and the values in use of dropdowns without a fixed list (category's). What
    // is known stays until the answers arrive.
    void load();

    Kind kind() const;
    const QList<Info>& all() const;  // in the server's order: built-in ones first
    QList<Info> editable() const;    // those users tag with: an editor's rows; not meta
    QList<Info> serverSet() const;   // those only the server sets: meta
    const Info* find(const QString& name) const;
    QSet<QString> names() const;
    QSet<QString> singleValueNames() const;
    QStringList knownValues(const QString& name) const;  // most used first

    // e.g. a rating that is not one of the server's rating values
    std::optional<QString> notAllowedProblem(const QString& namespaceName, const QString& name) const;

Q_SIGNALS:
    void changed();

private:
    void loadAtLogin();
    void loadKnownValues();

    connection::Connection* m_connection;
    Kind m_kind;
    QList<Info> m_infos;
    QHash<QString, QStringList> m_knownValues;
    int m_loadNumber = 0;
};

}  // namespace photobook::tag_editor
