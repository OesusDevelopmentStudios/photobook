/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QString>
#include <QStringList>

#include "ApiTypes.hpp"

namespace photobook::server_client
{

QString describeError(const ApiError& error);

}  // namespace photobook::server_client
