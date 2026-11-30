/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <functional>

#include <QFileInfo>
#include <QHash>
#include <QStringList>

#include "MediaLoader.hpp"

namespace photobook::fakes
{

// Answers loadInfo() with resultFor, if set, else with nextResult, and records the paths asked. The capture dates
// are set up before a folder is listed: readCaptureDate() only reads them, so it is thread-safe.
class FakeMediaLoader : public local_media::MediaLoader
{
public:
    using Result = std::expected<local_media::MediaInfo, local_media::MediaLoadError>;

    Result loadInfo(const QString& filePath) const override
    {
        requestedPaths.append(filePath);
        return resultFor ? resultFor(filePath) : nextResult;
    }

    QDateTime readCaptureDate(const QString& filePath) const override
    {
        return captureDates.value(QFileInfo(filePath).fileName());
    }

    Result nextResult = std::unexpected(local_media::MediaLoadError::FileNotFound);
    std::function<Result(const QString& filePath)> resultFor;  // a result per path
    QHash<QString, QDateTime> captureDates;                    // by file name
    mutable QStringList requestedPaths;                        // loadInfo() is called on one thread only
};

}  // namespace photobook::fakes
