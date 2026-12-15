/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "impl/KioTrash.hpp"

#include <KIO/CopyJob>
#include <QUrl>

#include "utils/JobResult.hpp"

namespace photobook::local_media
{

QFuture<std::expected<void, QString>> KioTrash::moveToTrash(const QString& filePath)
{
    return utils::resultOf(KIO::trash(QUrl::fromLocalFile(filePath), KIO::HideProgressInfo));
}

}  // namespace photobook::local_media
