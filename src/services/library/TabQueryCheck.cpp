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

void TabQueryCheck::check(const QString& query)
{
    const int checkNumber = ++m_checkNumber;
    server_client::ServerClient* client = m_connection->client();
    if (client == nullptr || m_connection->state() != connection::Connection::State::LoggedIn)
    {
        setResult(false, i18nc("@info", "Not connected to the server."), -1);
        return;
    }

    // As the library searches inside the tab: everything, also what the server's hidden filters would hide
    server_client::MediaQuery mediaQuery;
    mediaQuery.text = query.trimmed();
    const QString text = mediaQuery.text;
    mediaQuery.limit = 1;
    mediaQuery.includeHidden = true;
    setResult(true, {}, -1);
    client->searchMedia(mediaQuery)
        .then(this, [this, checkNumber, text](const server_client::Result<server_client::MediaPage>& answer) {
            if (checkNumber != m_checkNumber)
            {
                return;
            }

            if (!answer.has_value())
            {
                setResult(false, server_client::describeError(answer.error()), -1);
                return;
            }

            setResult(false, {}, answer->total.value_or(-1));
            Q_EMIT accepted(text);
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

int TabQueryCheck::mediaCount() const
{
    return m_mediaCount;
}

void TabQueryCheck::setResult(bool checking, const QString& errorMessage, int mediaCount)
{
    if (checking == m_checking && errorMessage == m_errorMessage && mediaCount == m_mediaCount)
    {
        return;
    }

    m_checking = checking;
    m_errorMessage = errorMessage;
    m_mediaCount = mediaCount;
    Q_EMIT changed();
}

}  // namespace photobook::library
