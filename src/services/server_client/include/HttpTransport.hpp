/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <functional>
#include <optional>
#include <stop_token>

#include <QByteArray>
#include <QFuture>
#include <QList>
#include <QPair>
#include <QString>
#include <QUrl>

namespace photobook::server_client
{

// A multipart/form-data body: text fields, and one file read from disk while it is sent.
struct MultipartForm
{
    QList<QPair<QByteArray, QByteArray>> fields;  // name, value
    QByteArray fileField;
    QString filePath;
    QString fileName;  // as the server sees it
    // Told how much of the body is sent while it is sent, in the transport's thread; may be left empty.
    std::function<void(qint64 bytesSent, qint64 bytesTotal)> onProgress;
};

// Where a successful answer's body goes instead of HttpResponse::body: into the file while it arrives, so a large file
// never sits in memory. Any other answer (e.g. Problem Details) keeps its body.
struct FileSink
{
    QString filePath;  // created, or emptied first
    // Told how much has arrived, in the transport's thread; may be left empty. bytesTotal is -1 if unknown.
    std::function<void(qint64 bytesReceived, qint64 bytesTotal)> onProgress;
    std::stop_token stopToken;  // a stop request ends the transfer at once, as if no answer had arrived
};

struct HttpRequest
{
    QByteArray method;
    QUrl url;
    QList<QPair<QByteArray, QByteArray>> headers;
    QByteArray body;
    std::optional<MultipartForm> form;  // instead of body
    std::optional<FileSink> sink;       // for the answer
};

struct HttpResponse
{
    int status = 0;  // 0 if no answer arrived
    QList<QPair<QByteArray, QByteArray>> headers;
    QByteArray body;
    QString networkError;  // why no answer arrived, or not all of it; empty if one did
    QString fileError;     // why the sink's file could not be written; the transfer stopped there

    QByteArray header(const QByteArray& name) const;  // case-insensitive; empty if missing
};

// Sends HTTP requests. The server client builds the requests and reads the answers; this only carries
// them, so tests can answer with canned responses instead of a network.
class HttpTransport
{
public:
    virtual ~HttpTransport();

    virtual QFuture<HttpResponse> send(const HttpRequest& request) = 0;
};

}  // namespace photobook::server_client
