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

// The same words whether the app or the server refuses a restricted tag
QString restrictedTagsMessage(const QStringList& tags);

// What to tell the user when the server cannot answer a request, or says why it refused it
QString describeError(const ApiError& error);

}  // namespace photobook::server_client
