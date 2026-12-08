/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>
#include <stop_token>

#include <QList>
#include <QObject>
#include <QStringList>
#include <QUrl>

#include "Connection.hpp"
#include "Settings.hpp"

namespace photobook::downloader
{

// Library files into a folder on this computer, one after another, each through ServerClient::download(). Files asked
// for while others are on their way join the same run. Stopping, logging out or destroying it removes the file on its
// way and drops the rest. The folder of the last download is remembered.
class Downloader : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)
    // The files of the run, and how many of them are done (also those that failed)
    Q_PROPERTY(int filesInRun READ filesInRun NOTIFY progressChanged)
    Q_PROPERTY(int filesDoneInRun READ filesDoneInRun NOTIFY progressChanged)
    Q_PROPERTY(QString currentFileName READ currentFileName NOTIFY progressChanged)
    // How much of the run's bytes has arrived, 0 to 1, so that a large file moves it too
    Q_PROPERTY(double runProgress READ runProgress NOTIFY runProgressChanged)
    // Where the folder dialog starts: the last folder used or chosen in Settings, else the Downloads folder
    Q_PROPERTY(QUrl folder READ folder WRITE setFolder NOTIFY folderChanged)
    Q_PROPERTY(QString folderPath READ folderPath NOTIFY folderChanged)  // as shown

public:
    Downloader(connection::Connection* connection, settings::Settings* settings, QObject* parent = nullptr);
    ~Downloader() override;

    // After those on their way already
    void download(const QList<server_client::Media>& media, const QUrl& folder);
    // finished() follows.
    Q_INVOKABLE void stop();

    bool isRunning() const;
    int filesInRun() const;
    int filesDoneInRun() const;
    QString currentFileName() const;
    double runProgress() const;
    QUrl folder() const;
    void setFolder(const QUrl& folder);  // kept in the settings
    QString folderPath() const;

Q_SIGNALS:
    void runningChanged();
    void progressChanged();
    void runProgressChanged();  // apart from progressChanged: it comes often while a file arrives
    void folderChanged();
    // The run is over: where the files went, why each of the others failed, and whether stop() ended it
    void finished(const QStringList& filePaths, const QStringList& failures, bool stopped);

private:
    struct Queued
    {
        server_client::Media media;
        QString folder;
    };

    void downloadNext();
    void fileDone(qint64 bytes);
    void finish(bool stopped);
    void setCurrentBytes(qint64 bytes);

    connection::Connection* m_connection;
    settings::Settings* m_settings;
    QList<Queued> m_queue;  // not yet started
    std::optional<Queued> m_current;
    std::stop_source m_stopCurrent;
    bool m_running = false;
    int m_filesInRun = 0;
    int m_filesDoneInRun = 0;
    qint64 m_bytesInRun = 0;
    qint64 m_bytesDoneInRun = 0;  // of the files that are done, whichever way they went
    qint64 m_currentBytes = 0;
    QStringList m_downloaded;
    QStringList m_failures;
};

}  // namespace photobook::downloader
