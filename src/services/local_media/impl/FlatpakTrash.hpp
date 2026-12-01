/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <functional>
#include <memory>

#include "Trash.hpp"
#include "hlp/FileLocation.hpp"

namespace photobook::local_media
{

// The Trash portal, and KIO's trash for files on other drives: the portal trashes those only if the drive's
// .Trash-<uid>/files and info are 0700, while the desktop itself makes them 0755.
class FlatpakTrash : public Trash
{
public:
    FlatpakTrash(std::unique_ptr<Trash> portal,
                 std::shared_ptr<Trash> kio,
                 std::function<FileLocation(const QString&)> locate = locateFile);

    QFuture<std::expected<void, QString>> moveToTrash(const QString& filePath) override;

private:
    std::unique_ptr<Trash> m_portal;
    std::shared_ptr<Trash> m_kio;  // shared with an answer still to come
    std::function<FileLocation(const QString&)> m_locate;
};

}  // namespace photobook::local_media
