/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "hlp/ProblemDetails.hpp"

#include <QJsonDocument>
#include <QJsonObject>

namespace photobook::server_client
{

ApiError apiErrorFrom(const HttpResponse& response)
{
    ApiError error;
    if (!response.networkError.isEmpty())
    {
        error.code = networkErrorCode;
        error.title = QStringLiteral("No answer from the server");
        error.detail = response.networkError;
        return error;
    }

    error.httpStatus = response.status;
    const QJsonObject problem = QJsonDocument::fromJson(response.body).object();
    if (!problem.value(QStringLiteral("code")).isString())
    {
        error.code = QStringLiteral("http_%1").arg(response.status);
        error.title = QStringLiteral("Unexpected answer from the server");
        error.detail = QStringLiteral("HTTP status %1").arg(response.status);
        return error;
    }

    error.code = problem.value(QStringLiteral("code")).toString();
    error.title = problem.value(QStringLiteral("title")).toString();
    error.detail = problem.value(QStringLiteral("detail")).toString();
    error.problem = problem;
    return error;
}

ApiError invalidResponse(const QString& reason)
{
    ApiError error;
    error.code = invalidResponseCode;
    error.title = QStringLiteral("Unexpected answer from the server");
    error.detail = reason;
    return error;
}

}  // namespace photobook::server_client
