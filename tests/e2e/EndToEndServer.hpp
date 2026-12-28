/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <chrono>
#include <memory>
#include <optional>

#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "Connection.hpp"
#include "ServerClientFactory.hpp"
#include "Settings.hpp"
#include "fakes/FakeTokenStore.hpp"

namespace photobook::e2e
{

// The accounts tests/e2e/run_end_to_end_tests.py creates, all with the same password
inline const QString userName = QStringLiteral("sample_user");               // may delete
inline const QString restrictedUserName = QStringLiteral("restrictedUser");  // sees up to rating:public; may not delete
inline const QString ownerRestrictedUserName =
    QStringLiteral("ownerRestrictedUser");  // restricted from character:owned_villain; may not delete

// A real server answers over the network, more slowly than the fakes of the unit tests.
constexpr std::chrono::milliseconds answerTimeout{10'000};

// The photobook-db server the script started, as it describes it in the environment
struct EndToEndServer
{
    QUrl url;
    QString password;  // of every account
    QString libraryDir;
    QString machineIdFile;  // the server's computer's machine ID: the app reading it is on that computer
    QString dataDir;        // the server's database: for what the API cannot do, e.g. tags the server added itself

    // Nothing unless the script set the environment, e.g. in a plain ctest run
    static std::optional<EndToEndServer> fromEnvironment()
    {
        const QString url = qEnvironmentVariable("PHOTOBOOK_E2E_SERVER_URL");
        if (url.isEmpty())
        {
            return std::nullopt;
        }

        return EndToEndServer{QUrl(url),
                              qEnvironmentVariable("PHOTOBOOK_E2E_PASSWORD"),
                              qEnvironmentVariable("PHOTOBOOK_E2E_LIBRARY_DIR"),
                              qEnvironmentVariable("PHOTOBOOK_E2E_MACHINE_ID_FILE"),
                              qEnvironmentVariable("PHOTOBOOK_E2E_DATA_DIR")};
    }
};

// Over real HTTP, with its settings in a temporary folder and the token in a fake keyring, never the user's own. A
// restart is a second one with the same settings file and keyring. appSpecificMachineId: as utils/MachineId.hpp makes
// it; empty: never asks where the library folder is.
class AppConnection
{
public:
    AppConnection(const QString& settingsFile,
                  std::shared_ptr<fakes::Keyring> keyring,
                  const QString& appSpecificMachineId = {})
        : m_settings(std::make_unique<settings::Settings>(settingsFile))
        , m_connection(
              std::make_unique<connection::Connection>(server_client::createServerClientFactory(),
                                                       std::make_unique<fakes::FakeTokenStore>(std::move(keyring)),
                                                       m_settings.get(),
                                                       appSpecificMachineId))
    {}

    connection::Connection& operator*() const
    {
        return *m_connection;
    }

    connection::Connection* operator->() const
    {
        return m_connection.get();
    }

    settings::Settings* settings() const
    {
        return m_settings.get();
    }

    // As on the connect page: the server's address, then the account. True once logged in.
    bool logIn(const EndToEndServer& server, const QString& username, const QString& password) const
    {
        using State = connection::Connection::State;
        m_connection->checkServer(server.url.toString());
        if (!QTest::qWaitFor([this]() { return m_connection->state() == State::ServerFound; }, answerTimeout))
        {
            return false;
        }

        m_connection->logIn(username, password);
        return QTest::qWaitFor([this]() { return m_connection->state() != State::LoggingIn; }, answerTimeout) &&
               m_connection->state() == State::LoggedIn;
    }

private:
    std::unique_ptr<settings::Settings> m_settings;
    std::unique_ptr<connection::Connection> m_connection;
};

}  // namespace photobook::e2e
