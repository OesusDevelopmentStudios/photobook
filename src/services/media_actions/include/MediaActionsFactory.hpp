/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include "MediaActions.hpp"

namespace photobook::media_actions
{

std::unique_ptr<MediaActions> createMediaActions(connection::Connection* connection);

}  // namespace photobook::media_actions
