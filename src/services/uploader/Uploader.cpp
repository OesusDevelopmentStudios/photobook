/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Uploader.hpp"

#include <algorithm>
#include <optional>

#include <KLocalizedString>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QPointer>
#include <QtConcurrentRun>

#include "ErrorMessages.hpp"
#include "FolderScanner.hpp"
#include "MediaLoader.hpp"
#include "utils/FileHash.hpp"

namespace
{

using photobook::server_client::ApiError;

// By its name, else its content: a file chosen in the dialog may have any name.
bool isVideoFile(const QString& filePath)
{
    return photobook::local_media::isVideoType(QMimeDatabase().mimeTypeForFile(filePath));
}

// A web address's name until it is fetched: its last part, else its host
QString shownName(const QString& path, const QUrl& webAddress)
{
    if (!path.isEmpty())
    {
        return QFileInfo(path).fileName();
    }

    return webAddress.fileName().isEmpty() ? webAddress.host() : webAddress.fileName();
}

}  // namespace

namespace photobook::uploader
{

Uploader::Uploader(connection::Connection* connection,
                   tag_editor::UploadTagEditor* tagEditor,
                   std::unique_ptr<local_media::Trash> trash,
                   local_media::WebMediaFetcher* webFetcher,
                   QObject* parent)
    : QAbstractListModel(parent)
    , m_connection(connection)
    , m_tagEditor(tagEditor)
    , m_trash(std::move(trash))
    , m_webFetcher(webFetcher)
{}

void Uploader::addFiles(const QList<QUrl>& fileUrls)
{
    QStringList filePaths;
    for (const QUrl& fileUrl : fileUrls)
    {
        filePaths.append(fileUrl.toLocalFile());
    }

    appendFiles(filePaths);
}

void Uploader::addFolder(const QUrl& folderUrl, bool includeSubfolders)
{
    if (++m_foldersBeingListed == 1)
    {
        Q_EMIT findingFilesChanged();
    }

    QtConcurrent::run(local_media::findMedia, folderUrl.toLocalFile(), includeSubfolders)
        .then(this, [this](const QStringList& paths) {
            appendFiles(paths);
            if (--m_foldersBeingListed == 0)
            {
                Q_EMIT findingFilesChanged();
            }
        });
}

int Uploader::addDropped(const QList<QUrl>& urls, bool includeSubfolders)
{
    QList<QUrl> files;
    QList<QUrl> webAddresses;
    int unreadable = 0;
    for (const QUrl& url : urls)
    {
        const QFileInfo item(url.toLocalFile());
        const bool webAddress = url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https");
        if (webAddress && m_webFetcher != nullptr)
        {
            webAddresses.append(url);
        }
        else if (!url.isLocalFile() || !item.exists())
        {
            ++unreadable;
        }
        else if (item.isDir())
        {
            addFolder(url, includeSubfolders);
        }
        else
        {
            files.append(url);
        }
    }

    addFiles(files);
    appendWebAddresses(webAddresses);
    return unreadable;
}

void Uploader::removeFile(int row)
{
    if (m_running || row < 0 || row >= count())
    {
        return;
    }

    beginRemoveRows({}, row, row);
    m_files.removeAt(row);
    endRemoveRows();
    Q_EMIT countChanged();
    Q_EMIT progressChanged();
}

void Uploader::clear()
{
    if (m_running || m_files.isEmpty())
    {
        return;
    }

    beginResetModel();
    m_files.clear();
    endResetModel();
    Q_EMIT countChanged();
    Q_EMIT progressChanged();
}

void Uploader::start()
{
    if (m_running || waitingCount() == 0)
    {
        return;
    }

    // A refused tag or album: nothing is called, and the tag editor says why.
    m_tagEditor->prepareUpload([this](const QStringList& tags) { startWith(tags); });
}

void Uploader::startWith(const QStringList& tags)
{
    if (waitingCount() == 0)
    {
        return;  // the files went while the albums were made
    }

    removeFilesThatMadeIt(true);  // the last upload's, kept for their message
    for (int row = 0; row < count(); ++row)
    {
        if (m_files.at(row).state == FileState::Failed)
        {
            setState(row, FileState::Waiting);
        }
    }

    setOutcome(std::nullopt);
    m_tags = tags;
    m_cancelled = false;
    m_filesInRun = count();  // every file left is waiting
    m_bytesInRun = 0;
    for (UploadFile& file : m_files)
    {
        file.inRun = true;
        m_bytesInRun += QFileInfo(file.path).size();
    }

    m_bytesDoneInRun = 0;
    m_tagEditor->setBusy(true);  // the same tags for every file
    setRunning(true);
    uploadNext();
}

void Uploader::cancel()
{
    m_cancelled = m_running;
}

void Uploader::dismissOutcome()
{
    setOutcome(std::nullopt);
}

int Uploader::count() const
{
    return static_cast<int>(m_files.size());
}

bool Uploader::isRunning() const
{
    return m_running;
}

bool Uploader::isFindingFiles() const
{
    return m_foldersBeingListed > 0;
}

int Uploader::waitingCount() const
{
    return countIn(FileState::Waiting) + countIn(FileState::Failed);
}

int Uploader::uploadedCount() const
{
    return countIn(FileState::Uploaded);
}

int Uploader::alreadyThereCount() const
{
    return countIn(FileState::AlreadyThere);
}

int Uploader::failedCount() const
{
    return countIn(FileState::Failed);
}

int Uploader::filesInRun() const
{
    return m_filesInRun;
}

// The run's files that are neither waiting nor being sent; after a cancel, the rest stays waiting.
int Uploader::filesDoneInRun() const
{
    return m_filesInRun - countInRun(FileState::Waiting) - countInRun(FileState::Uploading);
}

// By the files instead if they are all empty, so that the bar still moves.
double Uploader::runProgress() const
{
    if (m_bytesInRun == 0)
    {
        return m_filesInRun == 0 ? 0.0 : static_cast<double>(filesDoneInRun()) / m_filesInRun;
    }

    const double bytesSent = static_cast<double>(m_bytesDoneInRun) + m_currentFileShare * m_currentFileBytes;
    return std::min(1.0, bytesSent / static_cast<double>(m_bytesInRun));
}

QString Uploader::currentFileName() const
{
    const auto sending =
        std::ranges::find_if(m_files, [](const UploadFile& file) { return file.state == FileState::Uploading; });
    return sending == m_files.end() ? QString() : shownName(sending->path, sending->webAddress);
}

bool Uploader::movesOriginalsToTrash() const
{
    return m_moveOriginalsToTrash;
}

void Uploader::setMoveOriginalsToTrash(bool move)
{
    if (move != m_moveOriginalsToTrash)
    {
        m_moveOriginalsToTrash = move;
        Q_EMIT moveOriginalsToTrashChanged();
    }
}

bool Uploader::linksAsVariants() const
{
    return m_linkAsVariants;
}

void Uploader::setLinkAsVariants(bool link)
{
    if (link != m_linkAsVariants)
    {
        m_linkAsVariants = link;
        Q_EMIT linkAsVariantsChanged();
    }
}

bool Uploader::hasOutcome() const
{
    return m_outcome.has_value();
}

int Uploader::outcomeUploaded() const
{
    return m_outcome.value_or(Outcome{}).uploaded;
}

int Uploader::outcomeAlreadyThere() const
{
    return m_outcome.value_or(Outcome{}).alreadyThere;
}

int Uploader::outcomeFailed() const
{
    return m_outcome.value_or(Outcome{}).failed;
}

QString Uploader::outcomeLinkProblem() const
{
    return m_outcome.value_or(Outcome{}).linkProblem;
}

int Uploader::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant Uploader::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
    {
        return {};
    }

    const UploadFile& file = m_files.at(index.row());
    switch (role)
    {
    case FilePathRole:
        return file.webAddress.isEmpty() ? file.path : file.webAddress.toString();
    case FileNameRole:
    case Qt::DisplayRole:
        return shownName(file.path, file.webAddress);
    case FolderRole:
        return file.webAddress.isEmpty() ? QFileInfo(file.path).path() : file.webAddress.host();
    case StateRole:
        return QVariant::fromValue(file.state);
    case MessageRole:
        return file.message;
    default:
        return {};
    }
}

QHash<int, QByteArray> Uploader::roleNames() const
{
    return {
        {FilePathRole, "filePath"},
        {FileNameRole, "fileName"},
        {FolderRole, "folder"},
        {StateRole, "fileState"},
        {MessageRole, "message"},
    };
}

void Uploader::appendFiles(const QStringList& filePaths)
{
    QStringList newPaths;
    for (const QString& filePath : filePaths)
    {
        const bool listed = std::ranges::any_of(m_files, [&](const UploadFile& file) { return file.path == filePath; });
        if (!listed && !newPaths.contains(filePath))
        {
            newPaths.append(filePath);
        }
    }

    if (newPaths.isEmpty())
    {
        return;
    }

    beginInsertRows({}, count(), count() + static_cast<int>(newPaths.size()) - 1);
    for (const QString& filePath : newPaths)
    {
        m_files.append(UploadFile{.path = filePath, .webAddress = {}, .state = FileState::Waiting, .message = {}});
    }

    endInsertRows();
    Q_EMIT countChanged();
    Q_EMIT progressChanged();  // more files waiting
}

void Uploader::appendWebAddresses(const QList<QUrl>& urls)
{
    QList<QUrl> newAddresses;
    for (const QUrl& url : urls)
    {
        const bool listed =
            std::ranges::any_of(m_files, [&](const UploadFile& file) { return file.webAddress == url; });
        if (!listed && !newAddresses.contains(url))
        {
            newAddresses.append(url);
        }
    }

    if (newAddresses.isEmpty())
    {
        return;
    }

    beginInsertRows({}, count(), count() + static_cast<int>(newAddresses.size()) - 1);
    for (const QUrl& url : newAddresses)
    {
        m_files.append(UploadFile{.path = {}, .webAddress = url, .state = FileState::Waiting, .message = {}});
    }

    endInsertRows();
    Q_EMIT countChanged();
    Q_EMIT progressChanged();
}

void Uploader::uploadNext()
{
    m_bytesDoneInRun += m_currentFileBytes;  // the file before, if any
    m_currentFileBytes = 0;
    m_currentFileShare = 0;
    const auto waiting = std::ranges::find_if(
        m_files, [](const UploadFile& file) { return file.inRun && file.state == FileState::Waiting; });
    if (m_cancelled || waiting == m_files.end())
    {
        Q_EMIT runProgressChanged();
        linkThenFinish();
        return;
    }

    const int row = static_cast<int>(std::distance(m_files.begin(), waiting));
    m_currentFileBytes = QFileInfo(waiting->path).size();  // a web address's bytes are not counted: unknown at start
    Q_EMIT runProgressChanged();
    setState(row, FileState::Uploading);
    if (waiting->webAddress.isEmpty())
    {
        sendFile(row);
    }
    else
    {
        fetchThenSend(row);
    }
}

void Uploader::fetchThenSend(int row)
{
    m_webFetcher->fetch(m_files.at(row).webAddress).then(this, [this, row](const local_media::WebFetchResult& fetched) {
        if (!fetched.has_value())
        {
            fail(row, local_media::describe(fetched.error()));
            return;
        }

        setPath(row, *fetched);
        sendFile(row);
    });
}

void Uploader::sendFile(int row)
{
    const QString path = m_files.at(row).path;
    if (!m_connection->hasVideoSupport() && isVideoFile(path))
    {
        // Not sent: it may be gigabytes, only to be refused.
        fail(row, i18nc("@info", "This server does not take videos."));
        return;
    }

    // The SHA-256 is computed in the background: large files take a while.
    QtConcurrent::run(utils::sha256Of, path).then(this, [this, row](const std::optional<QString>& sha256) {
        if (!sha256.has_value())
        {
            fail(row, i18nc("@info", "The file cannot be read."));
            return;
        }

        send(row, *sha256);
    });
}

void Uploader::send(int row, const QString& sha256)
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        fail(row, i18nc("@info", "Not connected to the server."));
        return;
    }

    const QFileInfo file(m_files.at(row).path);
    server_client::MediaUpload upload;
    upload.filePath = file.absoluteFilePath();
    upload.originalFilename = file.fileName();
    upload.fileModified = file.lastModified();  // the date of the photo, if it has none of its own
    upload.sha256 = sha256;
    upload.tags = m_tags;
    upload.onProgress = [self = QPointer<Uploader>(this)](double share) {
        if (self)
        {
            self->setCurrentFileShare(share);
        }
    };
    client->uploadMedia(upload).then(
        this, [this, row, sha256](const server_client::Result<server_client::Media>& answer) {
            if (answer.has_value())
            {
                m_files[row].mediaId = answer->id;
                setState(row, FileState::Uploaded);
                fileIsOnTheServer(row);
                return;
            }

            // The same file, by its SHA-256: it is on the server.
            const ApiError& error = answer.error();
            const bool sameFile = error.code == QLatin1String("duplicate_media") &&
                                  error.problem.value(QStringLiteral("sha256")).toString() == sha256;
            if (!sameFile)
            {
                fail(row, server_client::describeError(error));
                return;
            }

            // Without the item's id (the user may not see it) there is nothing to add the tags to.
            const QJsonValue mediaId = error.problem.value(QStringLiteral("existing_media_id"));
            if (mediaId.isDouble())
            {
                m_files[row].mediaId = mediaId.toInt();
            }

            if (mediaId.isDouble() && !m_tags.isEmpty())
            {
                addTagsToDuplicate(row, mediaId.toInt());
                return;
            }

            setState(row, FileState::AlreadyThere);
            fileIsOnTheServer(row);
        });
}

void Uploader::addTagsToDuplicate(int row, int mediaId)
{
    const auto tagged = [this, row](const std::optional<QString>& problem) {
        setState(row,
                 FileState::AlreadyThere,
                 problem.has_value() ? i18nc("@info %1 is the reason", "Its tags could not be added: %1", *problem)
                                     : QString());
        fileIsOnTheServer(row);
    };
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)  // logged out while the file was sent
    {
        tagged(i18nc("@info", "Not connected to the server."));
        return;
    }

    client->changeMediaTags({mediaId}, server_client::TagChanges{m_tags, {}})
        .then(this, [tagged](const server_client::Result<QList<server_client::Media>>& answer) {
            tagged(answer.has_value() ? std::nullopt : std::optional(server_client::describeError(answer.error())));
        });
}

// The only place where an original goes: the server has a file with the same SHA-256. A fetched copy is no
// original: it is deleted.
void Uploader::fileIsOnTheServer(int row)
{
    if (!m_files.at(row).webAddress.isEmpty())
    {
        deleteFetchedCopy(row);
        uploadNext();
        return;
    }

    if (!m_moveOriginalsToTrash)
    {
        uploadNext();
        return;
    }

    m_trash->moveToTrash(m_files.at(row).path).then(this, [this, row](const std::expected<void, QString>& trashed) {
        if (!trashed.has_value())
        {
            addMessage(row, i18nc("@info %1 is the reason", "It could not be moved to the trash: %1", trashed.error()));
        }

        uploadNext();
    });
}

// Keeps the file's state; e.g. both its tags and the trash may have failed.
void Uploader::addMessage(int row, const QString& message)
{
    const UploadFile& file = m_files.at(row);
    setState(row, file.state, file.message.isEmpty() ? message : file.message + QLatin1Char('\n') + message);
}

void Uploader::fail(int row, const QString& message)
{
    deleteFetchedCopy(row);  // fetched again if it is sent again
    setState(row, FileState::Failed, message);
    uploadNext();
}

void Uploader::setPath(int row, const QString& path)
{
    m_files[row].path = path;
    Q_EMIT dataChanged(index(row), index(row), {FilePathRole, FileNameRole});
}

void Uploader::deleteFetchedCopy(int row)
{
    if (!m_files.at(row).webAddress.isEmpty() && !m_files.at(row).path.isEmpty())
    {
        QFile::remove(m_files.at(row).path);
        setPath(row, {});
    }
}

// The files that made it in this run, in the list's order. Before them, what the files left over from an earlier run
// are to be linked with, even if those fail again: all files of the list belong together.
QList<int> Uploader::mediaToLink() const
{
    QList<int> mediaIds;
    const auto add = [&mediaIds](const std::optional<int>& mediaId) {
        if (mediaId.has_value() && !mediaIds.contains(*mediaId))
        {
            mediaIds.append(*mediaId);
        }
    };
    const auto addOf = [this, &add](std::optional<int> UploadFile::* id) {
        for (const UploadFile& file : m_files)
        {
            if (file.inRun)
            {
                add(file.*id);
            }
        }
    };
    addOf(&UploadFile::linkWith);
    addOf(&UploadFile::mediaId);
    return mediaIds;
}

void Uploader::linkThenFinish()
{
    const QList<int> mediaIds = m_linkAsVariants ? mediaToLink() : QList<int>();
    if (mediaIds.isEmpty())
    {
        finish();
        return;
    }

    for (UploadFile& file : m_files)
    {
        if (file.inRun && (file.state == FileState::Failed || file.state == FileState::Waiting))
        {
            file.linkWith = mediaIds.first();
        }
    }

    if (mediaIds.size() < 2)
    {
        finish();
        return;
    }

    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        finish(i18nc("@info", "Not connected to the server."));
        return;
    }

    client->linkVariants(mediaIds).then(this, [this](const server_client::Result<QList<server_client::Media>>& linked) {
        finish(linked.has_value() ? QString() : server_client::describeError(linked.error()));
    });
}

void Uploader::finish(const QString& linkProblem)
{
    setOutcome(Outcome{.uploaded = countIn(FileState::Uploaded),
                       .alreadyThere = countIn(FileState::AlreadyThere),
                       .failed = countIn(FileState::Failed),
                       .linkProblem = linkProblem});
    removeFilesThatMadeIt(false);
    m_cancelled = false;
    m_tagEditor->setBusy(false);
    if (m_files.isEmpty())  // everything is on the server: ready for the next upload
    {
        m_tagEditor->clear();
        setMoveOriginalsToTrash(false);
        setLinkAsVariants(false);
    }

    setRunning(false);
    Q_EMIT finished();
}

void Uploader::removeFilesThatMadeIt(bool alsoThoseWithAMessage)
{
    const auto madeIt = [alsoThoseWithAMessage](const UploadFile& file) {
        const bool onTheServer = file.state == FileState::Uploaded || file.state == FileState::AlreadyThere;
        return onTheServer && (alsoThoseWithAMessage || file.message.isEmpty());
    };
    if (std::ranges::none_of(m_files, madeIt))
    {
        return;
    }

    beginResetModel();
    m_files.removeIf(madeIt);
    endResetModel();
    Q_EMIT countChanged();
    Q_EMIT progressChanged();
}

void Uploader::setOutcome(const std::optional<Outcome>& outcome)
{
    if (outcome.has_value() || m_outcome.has_value())
    {
        m_outcome = outcome;
        Q_EMIT outcomeChanged();
    }
}

void Uploader::setState(int row, FileState state, const QString& message)
{
    m_files[row].state = state;
    m_files[row].message = message;
    Q_EMIT dataChanged(index(row), index(row), {StateRole, MessageRole});
    Q_EMIT progressChanged();
}

int Uploader::countIn(FileState state) const
{
    return static_cast<int>(
        std::ranges::count_if(m_files, [state](const UploadFile& file) { return file.state == state; }));
}

int Uploader::countInRun(FileState state) const
{
    return static_cast<int>(
        std::ranges::count_if(m_files, [state](const UploadFile& file) { return file.inRun && file.state == state; }));
}

void Uploader::setCurrentFileShare(double share)
{
    m_currentFileShare = share;
    Q_EMIT runProgressChanged();
}

void Uploader::setRunning(bool running)
{
    if (running != m_running)
    {
        m_running = running;
        Q_EMIT runningChanged();
    }
}

}  // namespace photobook::uploader
