/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <functional>
#include <memory>

#include <QObject>
#include <QStringList>
#include <QUrl>

#include "ServerClient.hpp"
#include "Settings.hpp"
#include "TokenStore.hpp"

namespace photobook::connection
{

class Connection : public QObject
{
    Q_OBJECT

    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString serverAddress READ serverAddress NOTIFY serverChanged)
    Q_PROPERTY(QUrl webAdminUrl READ webAdminUrl NOTIFY serverChanged)
    Q_PROPERTY(QString serverDescription READ serverDescription NOTIFY serverChanged)
    Q_PROPERTY(bool plainHttp READ isPlainHttp NOTIFY serverChanged)
    Q_PROPERTY(bool videoSupport READ hasVideoSupport NOTIFY serverChanged)
    // A newer photobook-db, as the server's own check found it: its version (empty if none), whether apps of this
    // 0.x line can still connect after it, and the web admin's page about it
    Q_PROPERTY(QString serverUpdateVersion READ serverUpdateVersion NOTIFY serverChanged)
    Q_PROPERTY(bool serverUpdateSameLine READ serverUpdateSameLine NOTIFY serverChanged)
    Q_PROPERTY(QUrl serverUpdatePageUrl READ serverUpdatePageUrl NOTIFY serverChanged)
    Q_PROPERTY(QString username READ username NOTIFY userChanged)
    // Whether to offer Delete; the server checks it again
    Q_PROPERTY(bool mayDeleteMedia READ mayDeleteMedia NOTIFY userChanged)
    // Empty unless the server runs on this computer
    Q_PROPERTY(QString localLibraryDir READ localLibraryDir NOTIFY localLibraryDirChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QString keyringWarning READ keyringWarning NOTIFY keyringWarningChanged)

public:
    enum class State
    {
        NoServer,  // no server chosen yet, or the address did not work
        CheckingServer,
        ServerFound,
        LoggingIn,
        RestoringLogin,
        Offline,         // logged in last time, but the server does not answer now
        ServerUnusable,  // logged in last time, but the server answers that this app cannot use it, e.g. too old
        LoggedIn,
    };
    Q_ENUM(State)

    // Tests answer from canned responses through it.
    using ServerClientFactory = std::function<std::unique_ptr<server_client::ServerClient>(const QUrl&)>;

    // appSpecificMachineId: this computer's (utils/MachineId.hpp), to learn whether the server runs here too;
    // empty: never asked.
    Connection(ServerClientFactory serverClientFactory,
               std::unique_ptr<TokenStore> tokenStore,
               settings::Settings* settings,
               QString appSpecificMachineId = {},
               QObject* parent = nullptr);
    ~Connection() override;

    Q_INVOKABLE void restoreLogin();
    // "photos.example.org" or "raspberrypi.local:8737": without http:// or https://, https is tried first.
    Q_INVOKABLE void checkServer(const QString& typedAddress);
    Q_INVOKABLE void logIn(const QString& username, const QString& password);
    // Ends this device's login on the server too, if it answers; the local token is deleted in any case.
    Q_INVOKABLE void logOut();
    Q_INVOKABLE void changeServer();

    State state() const;
    QString serverAddress() const;
    QUrl webAdminUrl() const;  // the web admin's login page; empty without a server
    QString serverDescription() const;
    bool isPlainHttp() const;
    bool hasVideoSupport() const;  // false until the server's info has arrived
    QString serverUpdateVersion() const;
    bool serverUpdateSameLine() const;
    QUrl serverUpdatePageUrl() const;
    QString username() const;
    QStringList restrictedTags() const;
    bool mayDeleteMedia() const;
    QString localLibraryDir() const;
    QString token() const;  // empty when logged out
    QString errorMessage() const;
    QString keyringWarning() const;  // set if the login cannot be kept for the next start

    // Null before a server is found; logged in only while the state is LoggedIn.
    server_client::ServerClient* client() const;

Q_SIGNALS:
    void stateChanged();
    void serverChanged();
    void userChanged();
    void localLibraryDirChanged();
    void errorMessageChanged();
    void keyringWarningChanged();

private:
    void tryServerAddress(const QList<QUrl>& candidates, qsizetype index, int checkNumber);
    void acceptServer(const QUrl& serverUrl,
                      std::unique_ptr<server_client::ServerClient> client,
                      const server_client::ServerInfo& info);
    void finishLogin(const server_client::Login& login);
    void keepToken(const QString& token);
    void readCurrentUser();
    void checkKeptLogin();
    void askWhereTheLibraryIs();
    void setLocalLibraryDir(const QString& folder);
    void revokeOnServer(const QString& token);
    void setState(State state);
    void setErrorMessage(const QString& message);
    void setKeyringWarning(const TokenStoreError& error);
    QString keyringKey() const;

    ServerClientFactory m_serverClientFactory;
    std::unique_ptr<TokenStore> m_tokenStore;
    settings::Settings* m_settings;

    State m_state = State::NoServer;
    QUrl m_serverUrl;
    QString m_serverDescription;
    bool m_videoSupport = false;
    std::optional<server_client::ServerUpdate> m_serverUpdate;
    std::unique_ptr<server_client::ServerClient> m_client;
    std::unique_ptr<server_client::ServerClient> m_candidateClient;
    int m_checkNumber = 0;  // answers to an older check are ignored
    QString m_token;
    QString m_username;
    QStringList m_restrictedTags;
    bool m_mayDeleteMedia = false;
    QString m_errorMessage;
    QString m_keyringWarning;
    QString m_appSpecificMachineId;
    QString m_localLibraryDir;
};

}  // namespace photobook::connection
