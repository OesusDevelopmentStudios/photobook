/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QObject>

namespace photobook::library
{

class Albums;
class Library;
class LibraryTabs;

// What the current library tab shows: its filter and sort go to the grid of its kind, also when they change, and the
// other grid keeps the last tab's of its kind. A sort chosen in the sidebar stays with the tab.
class TabContent : public QObject
{
    Q_OBJECT

public:
    TabContent(LibraryTabs* tabs, Library* library, Albums* albums, QObject* parent = nullptr);

private:
    void showCurrentTab();

    LibraryTabs* m_tabs;
    Library* m_library;
    Albums* m_albums;
};

}  // namespace photobook::library
