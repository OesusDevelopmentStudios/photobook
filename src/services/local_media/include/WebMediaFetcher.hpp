/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <expected>
#include <memory>
#include <stop_token>

#include <QFuture>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;

namespace photobook::local_media
{

enum class WebFetchError
{
    NotAWebAddress,  // only http and https
    NotMedia,        // the answer is not a photo or video type the app shows, e.g. a web page
    TooLarge,
    Network,    // also an answer such as 404; the detail says which
    FileError,  // the file could not be written
    Stopped,
};

struct WebFetchFailure
{
    WebFetchError error = WebFetchError::Network;
    QString detail;  // the network's or the file's own message, where there is one
};

// The path the file was saved as, or why not
using WebFetchResult = std::expected<QString, WebFetchFailure>;

// A photo or video from a web address, e.g. an image dragged from a browser, into a file of the folder. It is not the
// library server: no login token is sent. Follows redirects (never from https to http); takes only a photo or video
// type the app shows, by the answer's Content-Type, and at most maxBytes. The file is named after the server's
// Content-Disposition or the address, with the type's suffix if it has none, " (2)" added when taken; it arrives as
// "<name>.part", and a failure or a stop leaves nothing behind. Used from one thread, the one it was made in.
class WebMediaFetcher
{
public:
    static constexpr qint64 defaultMaxBytes = qint64{200} * 1024 * 1024;

    explicit WebMediaFetcher(QString folder, qint64 maxBytes = defaultMaxBytes);
    ~WebMediaFetcher();

    QFuture<WebFetchResult> fetch(const QUrl& url, std::stop_token stopToken = {});

    // Files of an earlier run: none is needed any more.
    void emptyFolder() const;

private:
    QString m_folder;
    qint64 m_maxBytes;
    std::unique_ptr<QNetworkAccessManager> m_network;
};

// For the user; empty for Stopped, which needs no message
QString describe(const WebFetchFailure& failure);

}  // namespace photobook::local_media
