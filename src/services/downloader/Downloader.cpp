/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Downloader.hpp"

#include <algorithm>
#include <utility>

#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QStandardPaths>

#include <KLocalizedString>

#include "ErrorMessages.hpp"

namespace photobook::downloader
{

using connection::Connection;
using server_client::Media;
using server_client::Result;

Downloader::Downloader(connection::Connection* connection, settings::Settings* settings, QObject* parent)
    : QObject(parent)
    , m_connection(connection)
    , m_settings(settings)
{
    connect(m_connection, &Connection::stateChanged, this, [this]() {
        if (m_connection->state() != Connection::State::LoggedIn)
        {
            stop();
        }
    });
}

// The file on its way is removed at once, while the server client is still there. Its answer comes back at once
// too: unheard, as nobody may hear from an object being destroyed.
Downloader::~Downloader()
{
    blockSignals(true);
    m_stopCurrent.request_stop();
}

void Downloader::download(const QList<Media>& media, const QUrl& folder)
{
    if (media.isEmpty())
    {
        return;
    }

    setFolder(folder);
    for (const Media& file : media)
    {
        m_queue.append({file, folder.toLocalFile()});
        m_bytesInRun += file.fileSize;
    }

    m_filesInRun += media.size();
    Q_EMIT progressChanged();
    Q_EMIT runProgressChanged();
    if (!m_running)
    {
        m_running = true;
        Q_EMIT runningChanged();
        downloadNext();
    }
}

void Downloader::stop()
{
    if (!m_running)
    {
        return;
    }

    m_queue.clear();
    m_stopCurrent.request_stop();  // the file's answer comes as download_stopped
}

void Downloader::downloadNext()
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (m_queue.isEmpty() || client == nullptr)
    {
        finish(false);
        return;
    }

    m_current = m_queue.takeFirst();
    m_stopCurrent = std::stop_source();
    setCurrentBytes(0);
    Q_EMIT progressChanged();
    const auto onProgress = [self = QPointer(this)](qint64 bytesReceived, qint64) {
        if (self != nullptr)
        {
            self->setCurrentBytes(bytesReceived);
        }
    };
    client->download(m_current->media, m_current->folder, onProgress, m_stopCurrent.get_token())
        .then(this, [this, file = *m_current](const Result<QString>& path) {
            if (path.has_value())
            {
                m_downloaded.append(*path);
            }
            else if (path.error().code == server_client::downloadStoppedCode)
            {
                finish(true);
                return;
            }
            else
            {
                m_failures.append(i18nc("@info %1 is a file name, %2 the reason",
                                        "%1: %2",
                                        file.media.originalFilename,
                                        server_client::describeError(path.error())));
            }

            fileDone(file.media.fileSize);
            downloadNext();
        });
}

void Downloader::fileDone(qint64 bytes)
{
    m_bytesDoneInRun += bytes;
    ++m_filesDoneInRun;
    m_current.reset();
    m_currentBytes = 0;
    Q_EMIT progressChanged();
    Q_EMIT runProgressChanged();
}

void Downloader::finish(bool stopped)
{
    const QStringList downloaded = std::exchange(m_downloaded, {});
    const QStringList failures = std::exchange(m_failures, {});
    m_queue.clear();
    m_current.reset();
    m_filesInRun = 0;
    m_filesDoneInRun = 0;
    m_bytesInRun = 0;
    m_bytesDoneInRun = 0;
    m_currentBytes = 0;
    m_running = false;
    Q_EMIT progressChanged();
    Q_EMIT runProgressChanged();
    Q_EMIT runningChanged();
    Q_EMIT finished(downloaded, failures, stopped);
}

void Downloader::setCurrentBytes(qint64 bytes)
{
    if (bytes != m_currentBytes)
    {
        m_currentBytes = bytes;
        Q_EMIT runProgressChanged();
    }
}

bool Downloader::isRunning() const
{
    return m_running;
}

int Downloader::filesInRun() const
{
    return m_filesInRun;
}

int Downloader::filesDoneInRun() const
{
    return m_filesDoneInRun;
}

QString Downloader::currentFileName() const
{
    return m_current.has_value() ? m_current->media.originalFilename : QString();
}

double Downloader::runProgress() const
{
    if (m_bytesInRun <= 0)
    {
        return m_filesInRun > 0 ? double(m_filesDoneInRun) / m_filesInRun : 0;
    }

    return std::min(1.0, double(m_bytesDoneInRun + m_currentBytes) / double(m_bytesInRun));
}

void Downloader::setFolder(const QUrl& folder)
{
    m_settings->setDownloadFolder(folder.toLocalFile());
    Q_EMIT folderChanged();
}

QString Downloader::folderPath() const
{
    return QDir::toNativeSeparators(folder().toLocalFile());
}

QUrl Downloader::folder() const
{
    const std::optional<QString> remembered = m_settings->downloadFolder();
    return QUrl::fromLocalFile(remembered.has_value() && QFileInfo(*remembered).isDir()
                                   ? *remembered
                                   : QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
}

}  // namespace photobook::downloader
