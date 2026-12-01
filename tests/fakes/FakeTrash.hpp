/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include <QStringList>

#include "Trash.hpp"

namespace photobook::fakes
{

// Shared, so a test can look inside after handing the trash over.
struct TrashCan
{
    QStringList files;
    bool works = true;
    QString refusal = QStringLiteral("No trash here");  // the reason when it does not work
};

class FakeTrash : public local_media::Trash
{
public:
    explicit FakeTrash(std::shared_ptr<TrashCan> can)
        : m_can(std::move(can))
    {}

    QFuture<std::expected<void, QString>> moveToTrash(const QString& filePath) override
    {
        if (!m_can->works)
        {
            return QtFuture::makeReadyValueFuture(std::expected<void, QString>(std::unexpected(m_can->refusal)));
        }

        m_can->files.append(filePath);
        return QtFuture::makeReadyValueFuture(std::expected<void, QString>());
    }

private:
    std::shared_ptr<TrashCan> m_can;
};

}  // namespace photobook::fakes
