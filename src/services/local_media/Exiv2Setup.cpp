/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Exiv2Setup.hpp"

#include <QtGlobal>

#include <exiv2/exiv2.hpp>

namespace photobook::local_media
{

void initializeExiv2Once()
{
    static const bool initialized = [] {
        Exiv2::XmpParser::initialize();                // required before exiv2 is used from several threads
        Exiv2::LogMsg::setLevel(Exiv2::LogMsg::mute);  // warnings about unusual metadata are of no use here
        return true;
    }();

    Q_UNUSED(initialized)
}

}  // namespace photobook::local_media
