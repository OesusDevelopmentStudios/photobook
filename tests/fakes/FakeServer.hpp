/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <stop_token>

#include <QFile>
#include <QHash>
#include <QPromise>
#include <QSet>
#include <QUrlQuery>

#include "HttpTransport.hpp"

namespace photobook::fakes
{

inline server_client::HttpResponse response(int status, const QByteArray& body)
{
    server_client::HttpResponse answer;
    answer.status = status;
    answer.body = body;
    return answer;
}

inline server_client::HttpResponse problem(int status, const QByteArray& code)
{
    return response(status,
                    R"({"type":"t","title":"Problem","status":)" + QByteArray::number(status) + R"(,"code":)" +
                        ('"' + code + '"') + "}");
}

// A query parameter of the request, decoded; empty if it has none
inline QString queryValue(const server_client::HttpRequest& request, const QString& name)
{
    return QUrlQuery(request.url).queryItemValue(name, QUrl::FullyDecoded);
}

inline QByteArray authorizationOf(const server_client::HttpRequest& request)
{
    for (const auto& [name, value] : request.headers)
    {
        if (name == "Authorization")
        {
            return value;
        }
    }

    return {};
}

// Answers by method and address (without the query), with canned responses or a function. Addresses can
// be made unreachable, as if the server were off; answers can be held back, as if the network were slow.
// Records every request. A download's file is created at once and gets the body of a successful answer, as with the
// real transport; a held download ends at once on a stop request.
class FakeServer : public server_client::HttpTransport
{
public:
    using Handler = std::function<server_client::HttpResponse(const server_client::HttpRequest&)>;

    QFuture<server_client::HttpResponse> send(const server_client::HttpRequest& request) override
    {
        requests.append(request);
        if (unreachableOrigins.contains(request.url.adjusted(QUrl::RemovePath | QUrl::RemoveQuery).toString()))
        {
            server_client::HttpResponse noAnswer;
            noAnswer.networkError = QStringLiteral("Connection refused");
            return QtFuture::makeReadyValueFuture(noAnswer);
        }

        const QString key = keyOf(request.method, request.url);
        const server_client::HttpResponse answer =
            m_handlers.contains(key) ? m_handlers.value(key)(request) : m_answers.value(key, problem(404, "not_found"));
        if (request.sink.has_value())
        {
            QFile file(request.sink->filePath);
            if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            {
                server_client::HttpResponse notSent;
                notSent.fileError = file.errorString();
                return QtFuture::makeReadyValueFuture(notSent);
            }
        }

        if (!holdAnswers)
        {
            return QtFuture::makeReadyValueFuture(delivered(request.sink, answer));
        }

        HeldAnswer held{std::make_shared<QPromise<server_client::HttpResponse>>(), answer, request.sink, {}};
        if (request.sink.has_value())
        {
            held.stopping = std::make_shared<std::stop_callback<std::function<void()>>>(
                request.sink->stopToken, std::function<void()>([promise = held.promise]() {
                    server_client::HttpResponse aborted;
                    aborted.networkError = QStringLiteral("Operation canceled");
                    finish(*promise, aborted);
                }));
        }

        m_heldAnswers.append(held);
        return held.promise->future();
    }

    // Sends the answers held back so far, oldest first.
    void releaseAnswers()
    {
        const auto heldAnswers = std::exchange(m_heldAnswers, {});
        for (const HeldAnswer& held : heldAnswers)
        {
            release(held);
        }
    }

    // Sends one held answer, e.g. the first of two to arrive last.
    void releaseAnswer(qsizetype index)
    {
        release(m_heldAnswers.takeAt(index));
    }

    void answer(const char* method, const QString& url, const server_client::HttpResponse& answer)
    {
        m_answers.insert(keyOf(method, QUrl(url)), answer);
    }

    void answerWith(const char* method, const QString& url, Handler handler)
    {
        m_handlers.insert(keyOf(method, QUrl(url)), std::move(handler));
    }

    QList<server_client::HttpRequest> requestsTo(const char* method, const QString& url) const
    {
        QList<server_client::HttpRequest> found;
        for (const server_client::HttpRequest& request : requests)
        {
            if (keyOf(request.method, request.url) == keyOf(method, QUrl(url)))
            {
                found.append(request);
            }
        }

        return found;
    }

    QSet<QString> unreachableOrigins;
    bool holdAnswers = false;  // until releaseAnswers()
    QList<server_client::HttpRequest> requests;

private:
    struct HeldAnswer
    {
        std::shared_ptr<QPromise<server_client::HttpResponse>> promise;
        server_client::HttpResponse answer;
        std::optional<server_client::FileSink> sink;
        std::shared_ptr<void> stopping;  // the stop callback of a download, while it is held
    };

    // A download that was stopped is over already: nothing more goes into its file.
    static void release(const HeldAnswer& held)
    {
        if (!held.promise->future().isFinished())
        {
            finish(*held.promise, delivered(held.sink, held.answer));
        }
    }

    static void finish(QPromise<server_client::HttpResponse>& promise, const server_client::HttpResponse& answer)
    {
        if (promise.future().isFinished())
        {
            return;
        }

        promise.start();
        promise.addResult(answer);
        promise.finish();
    }

    // A successful answer's body goes into the download's file.
    static server_client::HttpResponse delivered(const std::optional<server_client::FileSink>& sink,
                                                 server_client::HttpResponse answer)
    {
        if (!sink.has_value() || answer.status < 200 || answer.status >= 300)
        {
            return answer;
        }

        QFile file(sink->filePath);
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            file.write(std::exchange(answer.body, {}));
        }

        if (sink->onProgress)
        {
            sink->onProgress(file.size(), file.size());
        }

        return answer;
    }

    static QString keyOf(const QByteArray& method, const QUrl& url)
    {
        return QString::fromLatin1(method) + QLatin1Char(' ') + url.adjusted(QUrl::RemoveQuery).toString();
    }

    QHash<QString, server_client::HttpResponse> m_answers;
    QHash<QString, Handler> m_handlers;
    QList<HeldAnswer> m_heldAnswers;
};

}  // namespace photobook::fakes
