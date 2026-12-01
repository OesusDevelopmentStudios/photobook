/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "impl/QtHttpTransport.hpp"

#include <chrono>
#include <memory>
#include <stop_token>

#include <QFile>
#include <QHttpMultiPart>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>

namespace
{

using photobook::server_client::HttpResponse;
using photobook::server_client::MultipartForm;

// A request is given up when no data moves for this long; a long upload that keeps moving is fine.
constexpr std::chrono::seconds transferTimeout{30};

HttpResponse responseFrom(QNetworkReply& reply)
{
    HttpResponse response;
    response.status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (response.status == 0)  // no answer at all; an HTTP error status is an answer
    {
        response.networkError = reply.errorString();
        return response;
    }

    for (const QNetworkReply::RawHeaderPair& header : reply.rawHeaderPairs())
    {
        response.headers.append({header.first, header.second});
    }

    if (reply.isOpen())  // not after abort()
    {
        response.body = reply.readAll();
    }

    return response;
}

bool isSuccess(const QNetworkReply& reply)
{
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    return status >= 200 && status < 300;
}

QHttpPart formPart(const QByteArray& contentDisposition)
{
    QHttpPart part;
    part.setRawHeader("Content-Disposition", contentDisposition);  // raw, so UTF-8 file names stay intact
    return part;
}

// Quotes would end the name early in the header; RFC 7578 percent-encodes them.
QByteArray quotedName(const QString& name)
{
    return '"' + name.toUtf8().replace('"', "%22") + '"';
}

}  // namespace

namespace photobook::server_client
{

QFuture<HttpResponse> QtHttpTransport::send(const HttpRequest& request)
{
    QNetworkRequest networkRequest(request.url);
    networkRequest.setTransferTimeout(transferTimeout);
    for (const auto& [name, value] : request.headers)
    {
        networkRequest.setRawHeader(name, value);
    }

    if (request.form.has_value())
    {
        return sendForm(networkRequest, request.method, *request.form);
    }

    if (request.sink.has_value())
    {
        return download(networkRequest, request.method, *request.sink);
    }

    return finished(m_network.sendCustomRequest(networkRequest, request.method, request.body));
}

QFuture<HttpResponse>
QtHttpTransport::sendForm(const QNetworkRequest& networkRequest, const QByteArray& method, const MultipartForm& form)
{
    auto multiPart = std::make_unique<QHttpMultiPart>(QHttpMultiPart::FormDataType);
    for (const auto& [name, value] : form.fields)
    {
        QHttpPart part = formPart("form-data; name=" + quotedName(QString::fromUtf8(name)));
        part.setBody(value);
        multiPart->append(part);
    }

    auto* file = new QFile(form.filePath, multiPart.get());  // read while it is sent, never all at once
    if (!file->open(QIODevice::ReadOnly))
    {
        HttpResponse response;
        response.networkError = QStringLiteral("Cannot read %1: %2").arg(form.filePath, file->errorString());
        return QtFuture::makeReadyValueFuture(response);
    }

    QHttpPart filePart = formPart("form-data; name=" + quotedName(QString::fromUtf8(form.fileField)) +
                                  "; filename=" + quotedName(form.fileName));
    filePart.setRawHeader("Content-Type", "application/octet-stream");  // the server looks at the content
    filePart.setBodyDevice(file);
    multiPart->append(filePart);

    QNetworkReply* reply = m_network.sendCustomRequest(networkRequest, method, multiPart.get());
    multiPart.release()->setParent(reply);  // lives as long as the request
    if (form.onProgress)
    {
        QObject::connect(reply, &QNetworkReply::uploadProgress, reply, form.onProgress);
    }

    return finished(reply);
}

QFuture<HttpResponse>
QtHttpTransport::download(const QNetworkRequest& networkRequest, const QByteArray& method, const FileSink& sink)
{
    HttpResponse notSent;
    if (sink.stopToken.stop_requested())
    {
        notSent.networkError = QStringLiteral("Stopped before it began");
        return QtFuture::makeReadyValueFuture(notSent);
    }

    auto file = std::make_shared<QFile>(sink.filePath);
    // Unbuffered: what has arrived is in the file, and the network hands it over in large pieces anyway.
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Unbuffered))
    {
        notSent.fileError = file->errorString();
        return QtFuture::makeReadyValueFuture(notSent);
    }

    QNetworkReply* reply = m_network.sendCustomRequest(networkRequest, method);
    auto fileError = std::make_shared<QString>();
    const auto writeArrived = [reply, file, fileError]() {
        if (reply->isOpen() && isSuccess(*reply) && fileError->isEmpty() && file->write(reply->readAll()) == -1)
        {
            *fileError = file->errorString();
            reply->abort();
        }
    };
    QObject::connect(reply, &QNetworkReply::readyRead, reply, writeArrived);
    if (sink.onProgress)
    {
        QObject::connect(reply, &QNetworkReply::downloadProgress, reply, sink.onProgress);
    }

    QFuture<HttpResponse> answer =
        QtFuture::connect(reply, &QNetworkReply::finished).then([reply, file, fileError, writeArrived]() {
            writeArrived();  // what came with the end
            if (fileError->isEmpty() && !file->flush())
            {
                *fileError = file->errorString();
            }

            file->close();
            HttpResponse response = responseFrom(*reply);
            // An answer that began well but broke off, e.g. the connection was lost, is not a whole file.
            if (response.networkError.isEmpty() && reply->error() != QNetworkReply::NoError && isSuccess(*reply))
            {
                response.networkError = reply->errorString();
            }

            response.fileError = *fileError;
            reply->deleteLater();
            return response;
        });

    // The reply may be gone by the time a stop is requested; it is aborted only while it runs.
    auto stopping = std::make_shared<std::stop_callback<std::function<void()>>>(
        sink.stopToken, std::function<void()>([reply = QPointer<QNetworkReply>(reply)]() {
            if (reply != nullptr && reply->isRunning())
            {
                reply->abort();
            }
        }));
    return answer.then([stopping](const HttpResponse& response) { return response; });
}

QFuture<HttpResponse> QtHttpTransport::finished(QNetworkReply* reply)
{
    return QtFuture::connect(reply, &QNetworkReply::finished).then([reply]() {
        const HttpResponse response = responseFrom(*reply);
        reply->deleteLater();
        return response;
    });
}

}  // namespace photobook::server_client
