/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "BulkTagEditor.hpp"

#include <algorithm>

#include <KLocalizedString>

namespace
{

using photobook::server_client::Media;
using photobook::tag_editor::BulkEditor;

QList<BulkEditor::Item> itemsOf(const QList<Media>& media)
{
    QList<BulkEditor::Item> items;
    for (const Media& item : media)
    {
        items.append({item.tags, item.autoTags});
    }

    return items;
}

}  // namespace

namespace photobook::tag_editor
{

BulkTagEditor::BulkTagEditor(connection::Connection* connection, Namespaces* namespaces, QObject* parent)
    : BulkEditor(connection, namespaces, TagSuggestions::Purpose::Adding, parent)
{}

void BulkTagEditor::setMedia(const QList<server_client::Media>& media)
{
    m_media = media;
    setItems(itemsOf(media));
}

void BulkTagEditor::send(server_client::ServerClient& client, const server_client::TagChanges& changes)
{
    QList<int> mediaIds;
    for (const server_client::Media& item : std::as_const(m_media))
    {
        mediaIds.append(item.id);
    }

    client.changeMediaTags(mediaIds, changes)
        .then(this, [this](const server_client::Result<QList<server_client::Media>>& answer) {
            if (!answer.has_value())
            {
                finishRefused(answer.error());
                return;
            }

            for (const server_client::Media& changed : *answer)
            {
                const auto shown = std::ranges::find(m_media, changed.id, &server_client::Media::id);
                if (shown != m_media.end())
                {
                    *shown = changed;
                }
            }

            finishApplied(itemsOf(m_media));
            for (const server_client::Media& changed : *answer)
            {
                Q_EMIT mediaUpdated(changed);
            }
        });
}

QString BulkTagEditor::tooManyMessage() const
{
    return i18nc("@info %1 is the most items, %2 how many are selected",
                 "At most %1 items can be changed at once; %2 are selected.",
                 maximumItemCount,
                 itemCount());
}

}  // namespace photobook::tag_editor
