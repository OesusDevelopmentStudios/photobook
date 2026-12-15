/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "utils/JobResult.hpp"

#include <KJob>

namespace photobook::utils
{

QFuture<std::expected<void, QString>> resultOf(KJob* job)
{
    // Read in the result signal: the job deletes itself after it.
    return QtFuture::connect(job, &KJob::result).then([](KJob* finishedJob) -> std::expected<void, QString> {
        if (finishedJob->error() != KJob::NoError)
        {
            return std::unexpected(finishedJob->errorString());
        }

        return {};
    });
}

}  // namespace photobook::utils
