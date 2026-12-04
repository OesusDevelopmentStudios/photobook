/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "ServerUpdateNotice.hpp"

#include <QDateTime>

namespace
{

constexpr qint64 secondsBetweenNotices = 24 * 3600;

}  // namespace

namespace photobook::updates
{

ServerUpdateNotice::ServerUpdateNotice(settings::Settings* settings, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
{}

void ServerUpdateNotice::offer(const QString& version, bool sameLine, const QUrl& pageUrl)
{
    if (version.isEmpty())
    {
        show({}, true, {});
        return;
    }

    // Read again the same day, e.g. after logging in, a notice shown stays as it is.
    const std::optional<QDateTime> lastNotice = m_settings->lastServerUpdateNotice();
    const QDateTime now = QDateTime::currentDateTimeUtc();
    if (version == m_settings->dismissedServerVersion() ||
        (lastNotice && lastNotice->secsTo(now) < secondsBetweenNotices))
    {
        return;
    }

    m_settings->setLastServerUpdateNotice(now);
    show(version, sameLine, pageUrl);
}

QString ServerUpdateNotice::version() const
{
    return m_version;
}

bool ServerUpdateNotice::sameLine() const
{
    return m_sameLine;
}

QUrl ServerUpdateNotice::pageUrl() const
{
    return m_pageUrl;
}

void ServerUpdateNotice::dismiss()
{
    if (m_version.isEmpty())
    {
        return;
    }

    m_settings->setDismissedServerVersion(m_version);
    show({}, true, {});
}

void ServerUpdateNotice::show(const QString& version, bool sameLine, const QUrl& pageUrl)
{
    if (version == m_version && sameLine == m_sameLine && pageUrl == m_pageUrl)
    {
        return;
    }

    m_version = version;
    m_sameLine = sameLine;
    m_pageUrl = pageUrl;
    Q_EMIT changed();
}

}  // namespace photobook::updates
