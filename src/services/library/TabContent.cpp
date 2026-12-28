/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "TabContent.hpp"

#include "Albums.hpp"
#include "Library.hpp"

namespace photobook::library
{

TabContent::TabContent(LibraryTabs* tabs, Library* library, Albums* albums, QObject* parent)
    : QObject(parent)
    , m_tabs(tabs)
    , m_library(library)
    , m_albums(albums)
{
    for (int row = 0; row < m_tabs->count(); ++row)
    {
        m_searches.append({m_tabs->at(row).kind, {}});
    }

    connect(m_tabs, &LibraryTabs::rowsInserted, this, [this](const QModelIndex&, int first, int last) {
        for (int row = first; row <= last; ++row)
        {
            m_searches.insert(row, {m_tabs->at(row).kind, {}});
        }
    });
    connect(m_tabs, &LibraryTabs::rowsRemoved, this, [this](const QModelIndex&, int first, int last) {
        m_searches.remove(first, last - first + 1);
    });
    connect(m_tabs,
            &LibraryTabs::rowsMoved,
            this,
            [this](const QModelIndex&, int first, int last, const QModelIndex&, int destination) {
                Q_ASSERT(first == last);  // the tabs move one at a time
                followMovedTab(first, destination);
            });
    connect(
        m_tabs, &LibraryTabs::dataChanged, this, [this](const QModelIndex& topLeft, const QModelIndex& bottomRight) {
            forgetSearchesOfOtherKinds(topLeft.row(), bottomRight.row());
        });
    connect(m_tabs, &LibraryTabs::currentChanged, this, &TabContent::showCurrentTab);
    showCurrentTab();
    connect(m_library, &Library::searchChanged, this, [this]() {
        if (m_tabs->currentKind() == LibraryTabs::Kind::Media)
        {
            m_tabs->setCurrentSort(Library::wordOf(m_library->order()));
        }

        keepSearch(LibraryTabs::Kind::Media, m_library->searchText());
    });
    connect(m_library, &Library::groupingChanged, this, [this]() {
        if (m_tabs->currentKind() == LibraryTabs::Kind::Media)
        {
            m_tabs->setCurrentGroup(Library::wordOf(m_library->grouping()));
        }
    });
    connect(m_albums, &Albums::sortChanged, this, [this]() {
        if (m_tabs->currentKind() == LibraryTabs::Kind::Albums)
        {
            m_tabs->setCurrentSort(Albums::wordOf(m_albums->sort()));
        }
    });
    connect(m_albums, &Albums::groupingChanged, this, [this]() {
        if (m_tabs->currentKind() == LibraryTabs::Kind::Albums)
        {
            m_tabs->setCurrentGroup(Albums::wordOf(m_albums->grouping()));
        }
    });
    connect(m_albums, &Albums::searchTextChanged, this, [this]() {
        keepSearch(LibraryTabs::Kind::Albums, m_albums->searchText());
    });
}

void TabContent::showCurrentTab()
{
    const LibraryTabs::Tab& tab = m_tabs->at(m_tabs->current());
    const QString& text = m_searches.at(m_tabs->current()).text;
    if (tab.kind == LibraryTabs::Kind::Media)
    {
        m_library->showTab(tab.query, text, Library::orderFromWord(tab.sort));
        m_library->setGrouping(Library::groupingFromWord(tab.group));
    }
    else
    {
        // The grouping first: a new sort may change the one shown, which would be told as the last tab's
        m_albums->setGrouping(Albums::groupingFromWord(tab.group));
        m_albums->showTab(tab.query, text, Albums::sortFromWord(tab.sort));
    }
}

// A search of the grid the current tab does not show is no tab's.
void TabContent::keepSearch(LibraryTabs::Kind kind, const QString& text)
{
    if (m_tabs->currentKind() == kind)
    {
        m_searches[m_tabs->current()].text = text;
    }
}

// Qt's destination is the row the moved one went before, in the list as it was.
void TabContent::followMovedTab(int from, int destination)
{
    m_searches.move(from, destination > from ? destination - 1 : destination);
}

void TabContent::forgetSearchesOfOtherKinds(int first, int last)
{
    for (int row = first; row <= last; ++row)
    {
        if (m_tabs->at(row).kind != m_searches.at(row).kind)
        {
            m_searches[row] = {m_tabs->at(row).kind, {}};
        }
    }
}

}  // namespace photobook::library
