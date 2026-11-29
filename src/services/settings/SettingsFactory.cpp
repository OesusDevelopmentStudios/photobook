/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "SettingsFactory.hpp"

#include <KSharedConfig>


namespace photobook::settings
{

std::unique_ptr<Settings> createSettings()
{
    return std::make_unique<Settings>(KSharedConfig::openConfig());
}

std::unique_ptr<Settings> createSettings(const QString& configFilePath)
{
    return std::make_unique<Settings>(KSharedConfig::openConfig(configFilePath, KConfig::SimpleConfig));
}

}  // namespace photobook::settings
