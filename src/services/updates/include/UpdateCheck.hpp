/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include <QObject>
#include <QString>
#include <QUrl>

#include "Settings.hpp"

class QNetworkAccessManager;
class QNetworkReply;

namespace photobook::updates
{

// The app's own update check (the server has one of its own). At the start, when it is on and the last check is a
// day old, it asks GitHub for the app's latest release, sending nothing but the app's version; a failure is silent and
// waits for the next day. A newer release the user has not dismissed becomes the notice, at most once a day.
class UpdateCheck : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ isEnabled WRITE setEnabled NOTIFY enabledChanged)
    // The notice to show now: the newer version, or empty; and its release page
    Q_PROPERTY(QString noticeVersion READ noticeVersion NOTIFY noticeChanged)
    Q_PROPERTY(QUrl releaseUrl READ releaseUrl NOTIFY noticeChanged)

public:
    static inline const QUrl githubLatestRelease{
        QStringLiteral("https://api.github.com/repos/OesusDevelopmentStudios/photobook/releases/latest")};

    UpdateCheck(settings::Settings* settings,
                QString currentVersion,
                QUrl latestRelease = githubLatestRelease,
                QObject* parent = nullptr);
    ~UpdateCheck() override;

    // Once, at the app's start. True if it asks GitHub: checked() follows.
    bool start();

    bool isEnabled() const;
    void setEnabled(bool enabled);  // remembered; turned off, the notice goes too

    QString noticeVersion() const;
    QUrl releaseUrl() const;

    // This version is not offered again; a newer one is.
    Q_INVOKABLE void dismiss();

Q_SIGNALS:
    void enabledChanged();
    void noticeChanged();
    void checked();  // a check ended, answered or not

private:
    void receive(QNetworkReply* reply);
    void offerNotice();
    void setNotice(const QString& version, const QUrl& releaseUrl);

    settings::Settings* m_settings;
    QString m_currentVersion;
    QUrl m_latestRelease;
    std::unique_ptr<QNetworkAccessManager> m_network;
    QString m_noticeVersion;
    QUrl m_releaseUrl;
};

}  // namespace photobook::updates
