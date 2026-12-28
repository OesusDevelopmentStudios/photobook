/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QObject>

#include "Settings.hpp"

namespace photobook::settings
{

// How wide the user made a sidebar, or several that share one width, kept between runs. In Kirigami grid units, so it
// scales with the system font; how much of the window it may take is the view's to limit.
class SidebarWidth : public QObject
{
    Q_OBJECT

    Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY widthChanged)
    Q_PROPERTY(qreal minimum READ minimum CONSTANT)

public:
    using Sidebar = Settings::Sidebar;

    SidebarWidth(Settings* settings, Sidebar sidebar, QObject* parent = nullptr);

    qreal width() const;
    void setWidth(qreal gridUnits);  // at least the minimum
    Q_INVOKABLE void reset();        // as it was before the user changed it

    qreal minimum() const;

Q_SIGNALS:
    void widthChanged();

private:
    Settings* m_settings;
    Sidebar m_sidebar;
    qreal m_width;
};

}  // namespace photobook::settings
