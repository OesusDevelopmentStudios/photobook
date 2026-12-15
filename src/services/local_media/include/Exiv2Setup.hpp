/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

namespace photobook::local_media
{

// Before any other use of exiv2, which is used from several threads
void initializeExiv2Once();

}  // namespace photobook::local_media
