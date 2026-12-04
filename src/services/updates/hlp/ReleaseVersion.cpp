/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "hlp/ReleaseVersion.hpp"

#include <array>
#include <optional>

#include <QRegularExpression>

namespace
{

// The last number: 0 with a suffix (before the release), 1 for the release itself
using Version = std::array<int, 4>;

std::optional<Version> parsed(const QString& text)
{
    static const QRegularExpression pattern(QStringLiteral(R"(^v?(\d+)\.(\d+)\.(\d+)(.*)$)"));
    const QRegularExpressionMatch match = pattern.match(text.trimmed());
    if (!match.hasMatch())
    {
        return std::nullopt;
    }

    return Version{match.captured(1).toInt(),
                   match.captured(2).toInt(),
                   match.captured(3).toInt(),
                   match.captured(4).isEmpty() ? 1 : 0};
}

}  // namespace

namespace photobook::updates
{

bool isNewerVersion(const QString& latest, const QString& current)
{
    const std::optional<Version> latestVersion = parsed(latest);
    const std::optional<Version> currentVersion = parsed(current);
    return latestVersion && currentVersion && *latestVersion > *currentVersion;
}

QString shownVersion(const QString& tag)
{
    return tag.startsWith(QLatin1Char('v')) ? tag.mid(1) : tag;
}

}  // namespace photobook::updates
