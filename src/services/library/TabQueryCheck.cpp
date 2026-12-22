/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "TabQueryCheck.hpp"

#include <KLocalizedString>

#include "ErrorMessages.hpp"
#include "ServerClient.hpp"

namespace photobook::library
{

TabQueryCheck::TabQueryCheck(connection::Connection* connection, QObject* parent)
    : QObject(parent)
    , m_connection(connection)
{}

void TabQueryCheck::check(const QString& query, LibraryTabs::Kind kind)
{
    const int checkNumber = ++m_checkNumber;
    if (const bool albums = kind == LibraryTabs::Kind::Albums; albums != m_countsAlbums)
    {
        m_countsAlbums = albums;
        Q_EMIT changed();
    }

    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        setResult(false, i18nc("@info", "Not connected to the server."), -1);
        return;
    }

    const QString text = query.trimmed();
    const auto answered = [this, checkNumber, text](const std::optional<QString>& refusal, int count) {
        if (checkNumber != m_checkNumber)
        {
            return;
        }

        setResult(false, refusal.value_or(QString()), refusal.has_value() ? -1 : count);
        if (!refusal.has_value())
        {
            Q_EMIT accepted(text);
        }
    };

    setResult(true, {}, -1);
    if (m_countsAlbums)
    {
        // As the album tabs search inside the tab
        client->albums({.text = text})
            .then(this, [answered](const server_client::Result<QList<server_client::Album>>& answer) {
                answered(answer.has_value() ? std::nullopt
                                            : std::optional(server_client::describeError(answer.error())),
                         answer.has_value() ? static_cast<int>(answer->size()) : -1);
            });
        return;
    }

    // As the library searches inside the tab
    server_client::MediaQuery mediaQuery;
    mediaQuery.text = text;
    mediaQuery.limit = 1;
    client->searchMedia(mediaQuery)
        .then(this, [answered](const server_client::Result<server_client::MediaPage>& answer) {
            answered(answer.has_value() ? std::nullopt : std::optional(server_client::describeError(answer.error())),
                     answer.has_value() ? answer->total.value_or(-1) : -1);
        });
}

void TabQueryCheck::clear()
{
    ++m_checkNumber;
    setResult(false, {}, -1);
}

bool TabQueryCheck::isChecking() const
{
    return m_checking;
}

QString TabQueryCheck::errorMessage() const
{
    return m_errorMessage;
}

int TabQueryCheck::count() const
{
    return m_count;
}

bool TabQueryCheck::countsAlbums() const
{
    return m_countsAlbums;
}

void TabQueryCheck::setResult(bool checking, const QString& errorMessage, int count)
{
    if (checking == m_checking && errorMessage == m_errorMessage && count == m_count)
    {
        return;
    }

    m_checking = checking;
    m_errorMessage = errorMessage;
    m_count = count;
    Q_EMIT changed();
}

}  // namespace photobook::library
