/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "impl/FlatpakTrash.hpp"

#include <KLocalizedString>
#include <QFileInfo>

namespace photobook::local_media
{

namespace
{

using Outcome = std::expected<void, QString>;

QFuture<Outcome> failed(const QString& reason)
{
    return QtFuture::makeReadyValueFuture(Outcome(std::unexpected(reason)));
}

}  // namespace

FlatpakTrash::FlatpakTrash(std::unique_ptr<Trash> portal,
                           std::shared_ptr<Trash> kio,
                           std::function<FileLocation(const QString&)> locate)
    : m_portal(std::move(portal))
    , m_kio(std::move(kio))
    , m_locate(std::move(locate))
{}

QFuture<Outcome> FlatpakTrash::moveToTrash(const QString& filePath)
{
    // The portal would trash the link's target, so it is not asked; KIO is not either, so that a link is
    // refused wherever it lies.
    if (QFileInfo(filePath).isSymLink())
    {
        return failed(i18nc("@info", "It is a link; neither it nor its target was moved."));
    }

    return m_portal->moveToTrash(filePath)
        .then([filePath, kio = m_kio, locate = m_locate](const Outcome& trashed) -> QFuture<Outcome> {
            if (trashed.has_value())
            {
                return QtFuture::makeReadyValueFuture(trashed);
            }

            const FileLocation location = locate(filePath);
            if (location.inDocumentPortal)
            {
                return failed(i18nc("@info", "The desktop did not give the app the right to move it."));
            }

            if (location.onHomeDevice)
            {
                return QtFuture::makeReadyValueFuture(trashed);
            }

            return kio->moveToTrash(filePath);
        })
        .unwrap();
}

}  // namespace photobook::local_media
