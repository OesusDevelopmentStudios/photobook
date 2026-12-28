/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include "LibraryTabs.hpp"

namespace photobook::library
{

class Albums;
class Library;

// What the current library tab shows: its filter, sort, group and search go to the grid of its kind, also when they
// change, and the other grid keeps the last tab's of its kind. A sort or group chosen in the sidebar stays with the
// tab; a search too, until the app closes or the tab gets another kind.
class TabContent : public QObject
{
    Q_OBJECT

public:
    TabContent(LibraryTabs* tabs, Library* library, Albums* albums, QObject* parent = nullptr);

private:
    struct TabSearch
    {
        LibraryTabs::Kind kind;
        QString text;
    };

    void showCurrentTab();
    void keepSearch(LibraryTabs::Kind kind, const QString& text);
    void followMovedTab(int from, int destination);
    void forgetSearchesOfOtherKinds(int first, int last);

    LibraryTabs* m_tabs;
    Library* m_library;
    Albums* m_albums;
    QList<TabSearch> m_searches;  // one for each tab, in the tabs' order
};

}  // namespace photobook::library
