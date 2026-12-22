/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "TabContent.hpp"

#include "Albums.hpp"
#include "Library.hpp"
#include "LibraryTabs.hpp"

namespace photobook::library
{

TabContent::TabContent(LibraryTabs* tabs, Library* library, Albums* albums, QObject* parent)
    : QObject(parent)
    , m_tabs(tabs)
    , m_library(library)
    , m_albums(albums)
{
    connect(m_tabs, &LibraryTabs::currentChanged, this, &TabContent::showCurrentTab);
    showCurrentTab();
    connect(m_library, &Library::searchChanged, this, [this]() {
        if (m_tabs->currentKind() == LibraryTabs::Kind::Media)
        {
            m_tabs->setCurrentSort(Library::wordOf(m_library->order()));
        }
    });
    connect(m_albums, &Albums::sortChanged, this, [this]() {
        if (m_tabs->currentKind() == LibraryTabs::Kind::Albums)
        {
            m_tabs->setCurrentSort(Albums::wordOf(m_albums->sort()));
        }
    });
}

void TabContent::showCurrentTab()
{
    const LibraryTabs::Tab& tab = m_tabs->at(m_tabs->current());
    if (tab.kind == LibraryTabs::Kind::Media)
    {
        m_library->setTabQuery(tab.query);
        const Library::Order order = Library::orderFromWord(tab.sort);
        if (order != m_library->order())  // chosen again, random would shuffle again
        {
            m_library->setOrder(order);
        }

        return;
    }

    m_albums->setTabQuery(tab.query);
    m_albums->setSort(Albums::sortFromWord(tab.sort));
}

}  // namespace photobook::library
