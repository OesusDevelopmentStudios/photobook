/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

namespace photobook::fakes
{

// A web server on this computer: each path answers with the bytes given for it (404 otherwise), then closes the
// connection, unless the answer is held open (for stopping a fetch while it loads).
class WebServer
{
public:
    WebServer()
    {
        m_server.listen(QHostAddress::LocalHost);
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this]() {
            while (QTcpSocket* socket = m_server.nextPendingConnection())
            {
                QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket]() { answer(socket); });
            }
        });
    }

    QUrl url(const QString& path) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(m_server.serverPort()).arg(path));
    }

    QHash<QByteArray, QByteArray> answers;  // by path
    QList<QByteArray> requests;
    bool holdOpen = false;

private:
    void answer(QTcpSocket* socket)
    {
        const QByteArray request = socket->readAll();
        requests.append(request);
        const QByteArray path = request.split(' ').value(1);
        socket->write(answers.value(path, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n"));
        if (!holdOpen)
        {
            socket->disconnectFromHost();
        }
    }

    QTcpServer m_server;
};

// A 200 answer with this type and body, the connection closed after it
inline QByteArray webAnswer(const QByteArray& type, const QByteArray& body, const QByteArray& moreHeaders = {})
{
    return "HTTP/1.1 200 OK\r\nContent-Type: " + type + "\r\nContent-Length: " + QByteArray::number(body.size()) +
           "\r\nConnection: close\r\n" + moreHeaders + "\r\n" + body;
}

}  // namespace photobook::fakes
