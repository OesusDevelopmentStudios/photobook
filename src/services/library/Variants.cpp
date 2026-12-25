/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Variants.hpp"

#include <algorithm>
#include <utility>

#include <KLocalizedString>

#include "ErrorMessages.hpp"
#include "utils/Duration.hpp"

namespace photobook::library
{

Variants::Variants(connection::Connection* connection, QObject* parent)
    : QAbstractListModel(parent)
    , m_connection(connection)
{
    connect(m_connection, &connection::Connection::stateChanged, this, [this]() {
        if (m_connection->loggedInClient() == nullptr)
        {
            setMedia(std::nullopt);
        }
    });
}

void Variants::setMedia(const std::optional<server_client::Media>& media)
{
    const int mediaId = media.has_value() ? media->id : -1;
    if (mediaId >= 0 && rowOf(mediaId) >= 0)
    {
        setCurrentId(mediaId);
        return;
    }

    ++m_groupNumber;
    setVariants({});
    setCurrentId(mediaId);
    if (media.has_value() && media->variantCount > 0)
    {
        load();
    }
}

void Variants::reload()
{
    if (m_currentId >= 0)
    {
        ++m_groupNumber;
        load();
    }
}

// Not shown if they cannot be loaded: the item itself is there all the same.
void Variants::load()
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        return;
    }

    client->mediaVariants(m_currentId)
        .then(this, [this, group = m_groupNumber](const server_client::Result<QList<server_client::Media>>& variants) {
            if (variants.has_value() && group == m_groupNumber)
            {
                setVariants(*variants);
            }
        });
}

void Variants::replaceMedia(const server_client::Media& media)
{
    const int row = rowOf(media.id);
    if (row >= 0)
    {
        m_variants[row] = media;
        Q_EMIT dataChanged(index(row), index(row));
    }
}

void Variants::choose(int row)
{
    if (row >= 0 && row < count() && row != m_currentRow)
    {
        const server_client::Media media = m_variants.at(row);  // the list may change with the answer
        Q_EMIT chosen(media);
    }
}

server_client::ServerClient* Variants::startChange(int row)
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (m_changing || client == nullptr || row < 0 || row >= count())
    {
        return nullptr;
    }

    setChanging(true);
    return client;
}

void Variants::putFirst(int row)
{
    server_client::ServerClient* client = row == 0 ? nullptr : startChange(row);
    if (client == nullptr)
    {
        return;
    }

    client->putVariantFirst(m_variants.at(row).id)
        .then(this,
              [this, group = m_groupNumber, mediaIds = ids()](
                  const server_client::Result<QList<server_client::Media>>& variants) {
                  setChanging(false);
                  if (!variants.has_value())
                  {
                      Q_EMIT changeFailed(i18nc("@info %1 is the reason",
                                                "The first variant did not change: %1",
                                                server_client::describeError(variants.error())));
                      return;
                  }

                  if (group == m_groupNumber)
                  {
                      setVariants(*variants);
                  }

                  Q_EMIT regrouped(mediaIds, {mediaIds.first()});
              });
}

void Variants::unlink(int row)
{
    server_client::ServerClient* client = startChange(row);
    if (client == nullptr)
    {
        return;
    }

    const int mediaId = m_variants.at(row).id;
    client->unlinkVariant(mediaId).then(
        this, [this, group = m_groupNumber, mediaIds = ids(), mediaId](const server_client::Result<void>& unlinked) {
            setChanging(false);
            if (!unlinked.has_value())
            {
                Q_EMIT changeFailed(i18nc("@info %1 is the reason",
                                          "Nothing was unlinked: %1",
                                          server_client::describeError(unlinked.error())));
                return;
            }

            if (group == m_groupNumber)
            {
                takeOut(mediaId);
            }

            QList<int> others = mediaIds;
            others.removeOne(mediaId);
            Q_EMIT regrouped(mediaIds, {others.first(), mediaId});
        });
}

void Variants::deleteCurrent()
{
    server_client::ServerClient* client = startChange(m_currentRow);
    if (client == nullptr)
    {
        return;
    }

    const int mediaId = m_currentId;
    client->deleteMedia({mediaId}).then(
        this, [this, group = m_groupNumber, mediaIds = ids(), mediaId](const server_client::Result<int>& deleted) {
            setChanging(false);
            if (!deleted.has_value())
            {
                Q_EMIT deleteFailed(i18nc("@info %1 is the reason",
                                          "Nothing was deleted: %1",
                                          server_client::describeError(deleted.error())));
                return;
            }

            QList<int> others = mediaIds;
            others.removeOne(mediaId);
            if (group == m_groupNumber)
            {
                const int row = rowOf(mediaId);
                const server_client::Media next = m_variants.at(row + 1 < count() ? row + 1 : row - 1);
                const bool shown = mediaId == m_currentId;  // else another variant was chosen meanwhile
                if (shown)
                {
                    setCurrentId(next.id);
                }

                takeOut(mediaId);
                if (shown)
                {
                    Q_EMIT chosen(next);
                }
            }

            Q_EMIT regrouped(mediaIds, {others.first()});
        });
}

// One left alone has no variants, and neither has the one on screen once it is out.
void Variants::takeOut(int mediaId)
{
    if (mediaId == m_currentId || count() <= 2)
    {
        setVariants({});
        return;
    }

    QList<server_client::Media> others = m_variants;
    others.removeAt(rowOf(mediaId));
    setVariants(others);
}

int Variants::count() const
{
    return static_cast<int>(m_variants.size());
}

int Variants::currentRow() const
{
    return m_currentRow;
}

bool Variants::isChanging() const
{
    return m_changing;
}

int Variants::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant Variants::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
    {
        return {};
    }

    const server_client::Media& media = m_variants.at(index.row());
    const server_client::ServerClient* client = m_connection->loggedInClient();
    const bool isVideo = media.mediaKind == server_client::MediaKind::Video;
    switch (role)
    {
    case FileNameRole:
    case Qt::DisplayRole:
        return media.originalFilename;
    case ThumbnailUrlRole:
        return client != nullptr ? client->thumbnailUrl(media.thumbnailLink, server_client::ThumbnailSize::Small)
                                 : QUrl();
    case IsVideoRole:
        return isVideo;
    case DurationTextRole:
        return isVideo ? utils::durationText(media.durationMs) : QString();
    default:
        return {};
    }
}

QHash<int, QByteArray> Variants::roleNames() const
{
    return {
        {FileNameRole, "fileName"},
        {ThumbnailUrlRole, "thumbnailUrl"},
        {IsVideoRole, "isVideo"},
        {DurationTextRole, "durationText"},
    };
}

void Variants::setVariants(const QList<server_client::Media>& variants)
{
    const int countBefore = count();
    if (countBefore > 0 || !variants.isEmpty())
    {
        beginResetModel();
        m_variants = variants;
        endResetModel();
    }

    setCurrentId(m_currentId);
    if (count() != countBefore)
    {
        Q_EMIT countChanged();
    }
}

void Variants::setCurrentId(int mediaId)
{
    m_currentId = mediaId;
    const int row = rowOf(mediaId);
    if (row != m_currentRow)
    {
        m_currentRow = row;
        Q_EMIT currentRowChanged();
    }
}

void Variants::setChanging(bool changing)
{
    if (changing != m_changing)
    {
        m_changing = changing;
        Q_EMIT changingChanged();
    }
}

QList<int> Variants::ids() const
{
    QList<int> ids;
    for (const server_client::Media& media : m_variants)
    {
        ids.append(media.id);
    }

    return ids;
}

int Variants::rowOf(int mediaId) const
{
    const auto found = std::ranges::find(m_variants, mediaId, &server_client::Media::id);
    return found == m_variants.end() ? -1 : static_cast<int>(std::distance(m_variants.begin(), found));
}

}  // namespace photobook::library
