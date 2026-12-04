/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

#include "Settings.hpp"

namespace photobook::updates
{

// A newer photobook-db, which the server's own daily check found and its info names: shown to every user, at most once
// a day, and not again once dismissed for that version. Fed by whoever reads the server's info.
class ServerUpdateNotice : public QObject
{
    Q_OBJECT
    // The release to show now (empty: none); whether apps of this 0.x line can still connect after it; the server's
    // page about it
    Q_PROPERTY(QString version READ version NOTIFY changed)
    Q_PROPERTY(bool sameLine READ sameLine NOTIFY changed)
    Q_PROPERTY(QUrl pageUrl READ pageUrl NOTIFY changed)

public:
    explicit ServerUpdateNotice(settings::Settings* settings, QObject* parent = nullptr);

    // What the server's info says, each time it is read; an empty version: none (the notice goes).
    void offer(const QString& version, bool sameLine, const QUrl& pageUrl);

    QString version() const;
    bool sameLine() const;
    QUrl pageUrl() const;

    // This version is not shown again; a newer one is.
    Q_INVOKABLE void dismiss();

Q_SIGNALS:
    void changed();

private:
    void show(const QString& version, bool sameLine, const QUrl& pageUrl);

    settings::Settings* m_settings;
    QString m_version;
    bool m_sameLine = true;
    QUrl m_pageUrl;
};

}  // namespace photobook::updates
