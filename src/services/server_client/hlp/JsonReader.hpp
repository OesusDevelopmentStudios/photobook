/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace photobook::server_client
{

// Reads the fields of a JSON object that the API promises. The first field that is missing or has the
// wrong type is remembered, and the getters then return empty values: check isValid() after reading.
class JsonReader
{
public:
    explicit JsonReader(const QJsonObject& object, const QString& context = {});

    QString string(const QString& key);
    int integer(const QString& key);
    std::optional<int> optionalInteger(const QString& key);  // null: nothing
    qint64 integer64(const QString& key);
    bool boolean(const QString& key);
    QDateTime dateTime(const QString& key);
    std::optional<QDateTime> optionalDateTime(const QString& key);  // null: nothing
    QDateTime wallClockTime(const QString& key);                    // a time without time zone, kept as it is
    QString optionalString(const QString& key);                     // null: empty
    QStringList stringList(const QString& key);
    std::optional<QStringList> optionalStringList(const QString& key);  // null: nothing
    QStringList stringListIfSent(const QString& key);                   // missing (an older server): empty
    QJsonObject object(const QString& key);

    void reject(const QString& key, const QString& reason);  // for checks the getters cannot make
    bool isValid() const;
    QString error() const;  // e.g. "user.username: missing"

private:
    QDateTime timeAsSent(const QString& key);
    QJsonValue field(const QString& key, QJsonValue::Type type);
    bool isNull(const QString& key) const;  // present, and null

    QJsonObject m_object;
    QString m_context;
    QString m_error;
};

}  // namespace photobook::server_client
