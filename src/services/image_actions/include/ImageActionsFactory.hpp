/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include "ImageActions.hpp"

namespace photobook::image_actions
{

std::unique_ptr<ImageActions> createImageActions(connection::Connection* connection);

}  // namespace photobook::image_actions
