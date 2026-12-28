/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QObject>
#include <QString>

#include "Connection.hpp"
#include "LibraryTabs.hpp"

namespace photobook::library
{

// Asks the server about a library tab's query before it is kept: whether the server takes it, and what it finds, i.e.
// what the tab holds: how many photos and videos, or albums. An answer to an older query is ignored.
class TabQueryCheck : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool checking READ isChecking NOTIFY changed)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY changed)  // why the server refused it; empty if it did not
    Q_PROPERTY(int count READ count NOTIFY changed)                    // -1 until known
    Q_PROPERTY(bool countsAlbums READ countsAlbums NOTIFY changed)     // else photos and videos

public:
    explicit TabQueryCheck(connection::Connection* connection, QObject* parent = nullptr);

    Q_INVOKABLE void check(const QString& query, photobook::library::LibraryTabs::Kind kind);  // empty: everything
    Q_INVOKABLE void clear();  // nothing known, nothing asked

    bool isChecking() const;
    QString errorMessage() const;
    int count() const;
    bool countsAlbums() const;

Q_SIGNALS:
    void changed();
    void accepted(const QString& query);  // the server took it, trimmed: it may be kept

private:
    void setResult(bool checking, const QString& errorMessage, int count);

    connection::Connection* m_connection;
    bool m_checking = false;
    QString m_errorMessage;
    int m_count = -1;
    bool m_countsAlbums = false;
    int m_checkNumber = 0;
};

}  // namespace photobook::library
