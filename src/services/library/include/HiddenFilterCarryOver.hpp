/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QObject>
#include <QString>

#include "Connection.hpp"
#include "LibraryTabs.hpp"
#include "Settings.hpp"

namespace photobook::library
{

// The hidden filters an older app kept on the server, which this app does not apply: once, at the first login, each
// becomes a "-filter" term of the first media tab's filter, unless it has that term already. The server keeps them for
// older apps. A server that could not be asked is asked again at the next login; one without them has none. Asked
// twice, e.g. logged in again before the answer, the second answer adds nothing.
class HiddenFilterCarryOver : public QObject
{
    Q_OBJECT

public:
    HiddenFilterCarryOver(connection::Connection* connection,
                          LibraryTabs* tabs,
                          settings::Settings* settings,
                          QObject* parent = nullptr);

Q_SIGNALS:
    void carriedOver(const QString& tabName);  // some were, into this tab

private:
    void carryOver();
    void addToFirstMediaTab(const QStringList& hiddenFilters);

    connection::Connection* m_connection;
    LibraryTabs* m_tabs;
    settings::Settings* m_settings;
};

}  // namespace photobook::library
