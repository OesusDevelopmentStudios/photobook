/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QList>

#include "ApiTypes.hpp"
#include "BulkEditor.hpp"

namespace photobook::tag_editor
{

// The media selected in the library grid
class BulkTagEditor : public BulkEditor
{
    Q_OBJECT

public:
    BulkTagEditor(connection::Connection* connection, Namespaces* namespaces, QObject* parent = nullptr);

    // The changes so far stay.
    void setMedia(const QList<server_client::Media>& media);

Q_SIGNALS:
    void mediaUpdated(const server_client::Media& media);  // one of them, as the server has it now

private:
    void send(server_client::ServerClient& client, const server_client::TagChanges& changes) override;
    QString tooManyMessage() const override;

    QList<server_client::Media> m_media;
};

}  // namespace photobook::tag_editor
