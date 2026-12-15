/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "impl/KioFileManager.hpp"

#include <KIO/OpenFileManagerWindowJob>
#include <QUrl>

#include "utils/JobResult.hpp"

namespace photobook::media_actions
{

QFuture<std::expected<void, QString>> KioFileManager::showFile(const QString& filePath)
{
    return utils::resultOf(KIO::highlightInFileManager({QUrl::fromLocalFile(filePath)}));
}

}  // namespace photobook::media_actions
