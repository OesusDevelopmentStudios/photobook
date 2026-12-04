/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "UpdateCheck.hpp"

#include <chrono>

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

#include "hlp/ReleaseVersion.hpp"

namespace
{

constexpr auto checkInterval = std::chrono::hours(24);  // between checks, and between notices
constexpr auto timeout = std::chrono::seconds(15);
constexpr qint64 answerMaxBytes = 1024 * 1024;  // a release's description is a few kilobytes

bool aDayAgoOrMore(const std::optional<QDateTime>& time)
{
    return !time || time->secsTo(QDateTime::currentDateTimeUtc()) >= std::chrono::seconds(checkInterval).count();
}

}  // namespace

namespace photobook::updates
{

UpdateCheck::UpdateCheck(settings::Settings* settings, QString currentVersion, QUrl latestRelease, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
    , m_currentVersion(std::move(currentVersion))
    , m_latestRelease(std::move(latestRelease))
    , m_network(std::make_unique<QNetworkAccessManager>())
{}

UpdateCheck::~UpdateCheck() = default;

bool UpdateCheck::start()
{
    if (!isEnabled() || !aDayAgoOrMore(m_settings->lastUpdateCheck()))
    {
        offerNotice();
        return false;
    }

    QNetworkRequest request(m_latestRelease);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("photobook/%1").arg(m_currentVersion));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setTransferTimeout(timeout);
    QNetworkReply* reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { receive(reply); });
    return true;
}

bool UpdateCheck::isEnabled() const
{
    return m_settings->updateCheckEnabled().value_or(true);
}

void UpdateCheck::setEnabled(bool enabled)
{
    if (enabled == isEnabled())
    {
        return;
    }

    m_settings->setUpdateCheckEnabled(enabled);
    if (!enabled)
    {
        setNotice({}, {});
    }

    Q_EMIT enabledChanged();
}

QString UpdateCheck::noticeVersion() const
{
    return m_noticeVersion;
}

QUrl UpdateCheck::releaseUrl() const
{
    return m_releaseUrl;
}

void UpdateCheck::dismiss()
{
    if (m_noticeVersion.isEmpty())
    {
        return;
    }

    m_settings->setDismissedAppVersion(m_noticeVersion);
    setNotice({}, {});
}

void UpdateCheck::receive(QNetworkReply* reply)
{
    reply->deleteLater();
    m_settings->setLastUpdateCheck(QDateTime::currentDateTimeUtc());  // a failure waits a day too
    const QJsonObject release = QJsonDocument::fromJson(reply->read(answerMaxBytes)).object();
    const QString tag = release.value(QLatin1String("tag_name")).toString();
    const QUrl url(release.value(QLatin1String("html_url")).toString());
    const bool onGitHub = url.scheme() == QLatin1String("https") && url.host() == QLatin1String("github.com");
    if (reply->error() == QNetworkReply::NoError && !tag.isEmpty() && onGitHub)
    {
        m_settings->setLatestAppRelease(shownVersion(tag), url);
    }

    offerNotice();
    Q_EMIT checked();
}

void UpdateCheck::offerNotice()
{
    const QString latest = m_settings->latestAppVersion().value_or(QString());
    const bool offered = isEnabled() && isNewerVersion(latest, m_currentVersion) &&
                         latest != m_settings->dismissedAppVersion() &&
                         aDayAgoOrMore(m_settings->lastAppUpdateNotice());
    if (!offered)
    {
        return;
    }

    m_settings->setLastAppUpdateNotice(QDateTime::currentDateTimeUtc());
    setNotice(latest, m_settings->latestAppReleaseUrl().value_or(QUrl()));
}

void UpdateCheck::setNotice(const QString& version, const QUrl& releaseUrl)
{
    if (version == m_noticeVersion && releaseUrl == m_releaseUrl)
    {
        return;
    }

    m_noticeVersion = version;
    m_releaseUrl = releaseUrl;
    Q_EMIT noticeChanged();
}

}  // namespace photobook::updates
