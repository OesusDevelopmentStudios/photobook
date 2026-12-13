/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "HiddenFilterCarryOver.hpp"

#include "ServerClient.hpp"

namespace photobook::library
{

namespace
{

constexpr int statusNotFound = 404;

}  // namespace

HiddenFilterCarryOver::HiddenFilterCarryOver(connection::Connection* connection,
                                             LibraryTabs* tabs,
                                             settings::Settings* settings,
                                             QObject* parent)
    : QObject(parent)
    , m_connection(connection)
    , m_tabs(tabs)
    , m_settings(settings)
{
    connect(m_connection, &connection::Connection::stateChanged, this, &HiddenFilterCarryOver::carryOver);
    // Already logged in: once its owner has connected to carriedOver
    QMetaObject::invokeMethod(this, &HiddenFilterCarryOver::carryOver, Qt::QueuedConnection);
}

void HiddenFilterCarryOver::carryOver()
{
    if (m_settings->hiddenFiltersCarriedOver() || m_connection->state() != connection::Connection::State::LoggedIn)
    {
        return;
    }

    server_client::ServerClient* client = m_connection->client();
    client->preferences().then(this, [this](const server_client::Result<server_client::Preferences>& answer) {
        if (answer.has_value())
        {
            addToFirstMediaTab(answer->hiddenFilters);
        }
        else if (answer.error().httpStatus != statusNotFound)
        {
            return;  // asked again at the next login
        }

        m_settings->setHiddenFiltersCarriedOver();
    });
}

void HiddenFilterCarryOver::addToFirstMediaTab(const QStringList& hiddenFilters)
{
    for (int row = 0; row < m_tabs->count(); ++row)
    {
        LibraryTabs::Tab tab = m_tabs->at(row);
        if (tab.kind != LibraryTabs::Kind::Media)
        {
            continue;
        }

        QStringList terms = tab.query.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        const qsizetype termsBefore = terms.size();
        for (const QString& hiddenFilter : hiddenFilters)
        {
            const QString term = QLatin1Char('-') + hiddenFilter;  // the server keeps none empty
            if (!terms.contains(term))
            {
                terms.append(term);
            }
        }

        if (terms.size() > termsBefore)
        {
            tab.query = terms.join(QLatin1Char(' '));
            m_tabs->update(row, tab);
            Q_EMIT carriedOver(tab.name);
        }

        return;
    }
}

}  // namespace photobook::library
