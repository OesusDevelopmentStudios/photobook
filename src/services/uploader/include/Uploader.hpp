/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>
#include <optional>

#include <QAbstractListModel>
#include <QList>
#include <QStringList>
#include <QUrl>

#include "ApiTypes.hpp"
#include "Connection.hpp"
#include "Trash.hpp"
#include "UploadTagEditor.hpp"
#include "WebMediaFetcher.hpp"

namespace photobook::uploader
{

// The files of an upload and their way to the server: one file at a time, with the tags of the upload. A file
// is on the server after 201 Created, or after a 409 duplicate with the same SHA-256; for a duplicate the
// upload's tags are added to the item the server has. Only then, and only if asked, does the original go to the
// trash. Any other answer leaves the file as it is, with the reason, and the next file goes on. A video fails at
// once, unsent, when the server does not take videos.
//
// If asked, the files of an upload are then linked as variants of each other, the first one in the list first; also
// those the server already had. A file that failed or was not sent is linked to them once it makes it later.
//
// When the upload ends, the files that made it without a problem leave the list; failed ones stay to be sent
// again, and so do files with a problem to tell (e.g. the trash failed) until the next upload. If none is left,
// the tags and options start afresh too. How the upload went is kept for the page until it is dismissed. Files
// added while an upload runs wait for the next one.
class Uploader : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)
    Q_PROPERTY(bool findingFiles READ isFindingFiles NOTIFY findingFilesChanged)
    // What start() would send: the files waiting and those that failed
    Q_PROPERTY(int waitingCount READ waitingCount NOTIFY progressChanged)
    Q_PROPERTY(int uploadedCount READ uploadedCount NOTIFY progressChanged)
    Q_PROPERTY(int alreadyThereCount READ alreadyThereCount NOTIFY progressChanged)
    Q_PROPERTY(int failedCount READ failedCount NOTIFY progressChanged)
    // The files of the last start(), and how many of them are done (also those that failed)
    Q_PROPERTY(int filesInRun READ filesInRun NOTIFY progressChanged)
    Q_PROPERTY(int filesDoneInRun READ filesDoneInRun NOTIFY progressChanged)
    // How much of the last start()'s bytes is sent, 0 to 1, so that a large file moves it too
    Q_PROPERTY(double runProgress READ runProgress NOTIFY runProgressChanged)
    Q_PROPERTY(QString currentFileName READ currentFileName NOTIFY progressChanged)
    Q_PROPERTY(bool moveOriginalsToTrash READ movesOriginalsToTrash WRITE setMoveOriginalsToTrash NOTIFY
                   moveOriginalsToTrashChanged)  // off by default
    Q_PROPERTY(
        bool linkAsVariants READ linksAsVariants WRITE setLinkAsVariants NOTIFY linkAsVariantsChanged)  // the same
    // How the last upload went, after its files left the list
    Q_PROPERTY(bool hasOutcome READ hasOutcome NOTIFY outcomeChanged)
    Q_PROPERTY(int outcomeUploaded READ outcomeUploaded NOTIFY outcomeChanged)
    Q_PROPERTY(int outcomeAlreadyThere READ outcomeAlreadyThere NOTIFY outcomeChanged)
    Q_PROPERTY(int outcomeFailed READ outcomeFailed NOTIFY outcomeChanged)
    Q_PROPERTY(QString outcomeLinkProblem READ outcomeLinkProblem NOTIFY outcomeChanged)  // why they are not linked

public:
    enum class FileState
    {
        Waiting,
        Uploading,
        Uploaded,
        AlreadyThere,  // the server had the same file
        Failed,
    };
    Q_ENUM(FileState)

    enum Role
    {
        FilePathRole = Qt::UserRole + 1,
        FileNameRole,
        FolderRole,
        StateRole,
        MessageRole,  // why it failed, or what else happened
    };

    // trash: where originals go when asked; webFetcher: for dropped web media; none, and they cannot be added
    Uploader(connection::Connection* connection,
             tag_editor::UploadTagEditor* tagEditor,
             std::unique_ptr<local_media::Trash> trash,
             local_media::WebMediaFetcher* webFetcher = nullptr,
             QObject* parent = nullptr);

    // Files chosen in a file dialog; ones on the list already are left out.
    Q_INVOKABLE void addFiles(const QList<QUrl>& fileUrls);
    // The folder's images and videos, with includeSubfolders also those below it; listed in the background.
    Q_INVOKABLE void addFolder(const QUrl& folderUrl, bool includeSubfolders);
    // Dropped items: files as addFiles(), folders as addFolder(), web addresses (http, https) as items fetched when
    // their turn comes; the fetched copy is sent, never moved to the trash, and deleted afterwards however it went.
    // Gives how many could not be read: paths that do not exist here (e.g. a file in another sandboxed app's own
    // document folder), other addresses.
    Q_INVOKABLE int addDropped(const QList<QUrl>& urls, bool includeSubfolders);
    Q_INVOKABLE void removeFile(int row);  // not while running
    Q_INVOKABLE void clear();              // not while running

    // Sends the files still waiting and those that failed, with the tag editor's tags, once the new albums among them
    // are made; nothing if one of those is refused.
    Q_INVOKABLE void start();
    Q_INVOKABLE void cancel();  // after the current file
    Q_INVOKABLE void dismissOutcome();

    int count() const;
    bool isRunning() const;
    bool isFindingFiles() const;
    int waitingCount() const;
    int uploadedCount() const;
    int alreadyThereCount() const;
    int failedCount() const;
    int filesInRun() const;
    int filesDoneInRun() const;
    double runProgress() const;
    QString currentFileName() const;
    bool movesOriginalsToTrash() const;
    void setMoveOriginalsToTrash(bool move);
    bool linksAsVariants() const;
    void setLinkAsVariants(bool link);
    bool hasOutcome() const;
    int outcomeUploaded() const;
    int outcomeAlreadyThere() const;
    int outcomeFailed() const;
    QString outcomeLinkProblem() const;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

Q_SIGNALS:
    void countChanged();
    void runningChanged();
    void findingFilesChanged();
    void progressChanged();
    void runProgressChanged();  // apart from progressChanged: it comes often while a file is sent
    void moveOriginalsToTrashChanged();
    void linkAsVariantsChanged();
    void outcomeChanged();
    void finished();  // the files are done, or the rest was cancelled

private:
    struct UploadFile
    {
        QString path;     // for a web address, its fetched copy while it is being sent
        QUrl webAddress;  // a dropped web address; empty for a file
        FileState state = FileState::Waiting;
        QString message;
        bool inRun = false;                // sent by the upload that is running, or was the last
        std::optional<int> mediaId = {};   // on the server; none if the user may not see it
        std::optional<int> linkWith = {};  // the first of its upload's variants, when it did not make it with them
    };

    struct Outcome
    {
        int uploaded = 0;
        int alreadyThere = 0;
        int failed = 0;
        QString linkProblem = {};
    };

    void appendFiles(const QStringList& filePaths);
    void appendWebAddresses(const QList<QUrl>& urls);
    void startWith(const QStringList& tags);  // once the new albums among them are made
    void uploadNext();
    void fetchThenSend(int row);
    void sendFile(int row);
    void setPath(int row, const QString& path);
    void deleteFetchedCopy(int row);
    void send(int row, const QString& sha256);
    void addTagsToDuplicate(int row, int mediaId);
    void fileIsOnTheServer(int row);
    void addMessage(int row, const QString& message);
    void fail(int row, const QString& message);
    QList<int> mediaToLink() const;
    void linkThenFinish();
    void finish(const QString& linkProblem = {});
    void removeFilesThatMadeIt(bool alsoThoseWithAMessage);
    void setOutcome(const std::optional<Outcome>& outcome);
    void setState(int row, FileState state, const QString& message = {});
    int countIn(FileState state) const;
    int countInRun(FileState state) const;
    void setRunning(bool running);
    void setCurrentFileShare(double share);

    connection::Connection* m_connection;
    tag_editor::UploadTagEditor* m_tagEditor;
    std::unique_ptr<local_media::Trash> m_trash;
    local_media::WebMediaFetcher* m_webFetcher;
    QList<UploadFile> m_files;
    QStringList m_tags;  // of the upload that is running
    bool m_running = false;
    bool m_cancelled = false;
    int m_filesInRun = 0;
    qint64 m_bytesInRun = 0;
    qint64 m_bytesDoneInRun = 0;  // of the files that are done, whichever way they went
    qint64 m_currentFileBytes = 0;
    double m_currentFileShare = 0;  // 0 to 1
    bool m_moveOriginalsToTrash = false;
    bool m_linkAsVariants = false;
    int m_foldersBeingListed = 0;
    std::optional<Outcome> m_outcome;
};

}  // namespace photobook::uploader
