/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "ErrorMessages.hpp"

#include <KLocalizedString>

namespace photobook::server_client
{

QString describeError(const ApiError& error)
{
    if (error.code == networkErrorCode)
    {
        return i18nc("@info %1 is the reason, e.g. Connection refused", "The server does not answer: %1", error.detail);
    }

    return error.detail.isEmpty()
               ? error.title
               : i18nc("@info %1 is a title, %2 an explanation", "%1. %2", error.title, error.detail);
}

}  // namespace photobook::server_client
