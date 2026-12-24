/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "SidebarWidth.hpp"

#include <algorithm>

namespace
{

using Sidebar = photobook::settings::Settings::Sidebar;

// The Settings page's search has a long placeholder: narrower, the style would wrap it, also with a wide font.
constexpr qreal settingsPageWidth = 13;

qreal minimumOf(Sidebar sidebar)
{
    return sidebar == Sidebar::SettingsPage ? settingsPageWidth : 10;
}

qreal defaultOf(Sidebar sidebar)
{
    return sidebar == Sidebar::SettingsPage ? settingsPageWidth : 14;
}

}  // namespace

namespace photobook::settings
{

SidebarWidth::SidebarWidth(Settings* settings, Sidebar sidebar, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
    , m_sidebar(sidebar)
    , m_width(std::max(settings->sidebarWidth(sidebar).value_or(defaultOf(sidebar)), minimumOf(sidebar)))
{}

qreal SidebarWidth::width() const
{
    return m_width;
}

void SidebarWidth::setWidth(qreal gridUnits)
{
    const qreal width = std::max(gridUnits, minimum());
    if (width != m_width)
    {
        m_width = width;
        m_settings->setSidebarWidth(m_sidebar, width);
        Q_EMIT widthChanged();
    }
}

void SidebarWidth::reset()
{
    setWidth(defaultOf(m_sidebar));
}

qreal SidebarWidth::minimum() const
{
    return minimumOf(m_sidebar);
}

}  // namespace photobook::settings
