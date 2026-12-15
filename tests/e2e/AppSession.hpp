/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <expected>
#include <memory>
#include <optional>
#include <utility>

#include <QDir>
#include <QDirIterator>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QSignalSpy>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "Albums.hpp"
#include "ApiTypes.hpp"
#include "HiddenFilterCarryOver.hpp"
#include "Library.hpp"
#include "LibraryTabs.hpp"
#include "Namespaces.hpp"
#include "TagEditor.hpp"
#include "UploadTagEditor.hpp"
#include "Uploader.hpp"
#include "e2e/EndToEndServer.hpp"
#include "fakes/FakeTrash.hpp"

namespace photobook::e2e
{

// Random pixels make every image new to the server, which refuses a file it already has.
inline bool writeSampleImage(const QString& filePath, QSize size)
{
    QImage image(size, QImage::Format_RGB32);
    for (int y = 0; y < image.height(); ++y)
    {
        for (int x = 0; x < image.width(); ++x)
        {
            image.setPixel(x, y, QRandomGenerator::global()->generate() | 0xff000000);
        }
    }

    return image.save(filePath);
}

inline QStringList fileNamesOf(const QList<server_client::Media>& images)
{
    QStringList names;
    for (const server_client::Media& image : images)
    {
        names.append(image.originalFilename);
    }

    return names;
}

// For a search whose order does not matter
inline QStringList sortedFileNamesOf(const QList<server_client::Media>& images)
{
    QStringList names = fileNamesOf(images);
    names.sort();
    return names;
}

// The server stores a file as e.g. "photo/sample_artist/2026/beach_3f2a….png": named after the original and its hash.
inline QStringList storedFiles(const EndToEndServer& server, const QString& originalStem)
{
    const QDir library(server.libraryDir);
    QStringList files;
    QDirIterator found(
        server.libraryDir, {originalStem + QStringLiteral("_*")}, QDir::Files, QDirIterator::Subdirectories);
    while (found.hasNext())
    {
        files.append(library.relativeFilePath(found.next()));
    }

    return files;
}

// The app's services as AppManager wires them, for one user. Originals go to a fake trash, which only notes them.
class AppSession
{
public:
    // {namespace, value}, as typed into a namespace's row
    using TypedTag = std::pair<QString, QString>;

    AppSession()
        : m_connection(m_folder.filePath(QStringLiteral("photobookrc")), std::make_shared<fakes::Keyring>())
        , m_namespaces(std::make_unique<tag_editor::Namespaces>(&*m_connection))
        , m_uploadTagEditor(std::make_unique<tag_editor::UploadTagEditor>(&*m_connection, m_namespaces.get()))
        , m_uploader(std::make_unique<uploader::Uploader>(
              &*m_connection, m_uploadTagEditor.get(), std::make_unique<fakes::FakeTrash>(m_trashCan)))
        , m_library(std::make_unique<library::Library>(&*m_connection))
        , m_albums(std::make_unique<library::Albums>(&*m_connection, m_connection.settings()))
        , m_albumImages(std::make_unique<library::Library>(&*m_connection, library::Library::Content::Album))
        , m_tagEditor(std::make_unique<tag_editor::TagEditor>(&*m_connection, m_namespaces.get()))
    {}

    bool logIn(const EndToEndServer& server, const QString& username)
    {
        m_username = username;
        return m_connection.logIn(server, username, server.password);
    }

    connection::Connection& connection()
    {
        return *m_connection;
    }

    settings::Settings* settings() const
    {
        return m_connection.settings();
    }

    uploader::Uploader& uploader()
    {
        return *m_uploader;
    }

    tag_editor::UploadTagEditor& uploadTagEditor()
    {
        return *m_uploadTagEditor;
    }

    const fakes::TrashCan& trashCan() const
    {
        return *m_trashCan;
    }

    // Empty if it could not be written
    QString newSampleImage(const QString& stem, const QString& suffix = QStringLiteral("png"), QSize size = {16, 16})
    {
        const QString filePath = m_folder.filePath(stem + QLatin1Char('.') + suffix);
        return writeSampleImage(filePath, size) ? filePath : QString();
    }

    // The upload page's steps: the tags typed into their rows, the file added, Start
    std::pair<uploader::Uploader::FileState, QString> upload(const QString& filePath, const QList<TypedTag>& tags)
    {
        m_uploader->clear();
        m_uploadTagEditor->clear();
        m_uploadTagEditor->load();
        for (const auto& [namespaceName, typedName] : tags)
        {
            if (!m_uploadTagEditor->addTag(namespaceName, typedName))
            {
                return {uploader::Uploader::FileState::Failed, m_uploadTagEditor->errorMessage()};
            }
        }

        m_uploader->addFiles({QUrl::fromLocalFile(filePath)});
        if (!QTest::qWaitFor([this]() { return m_uploader->waitingCount() == 1; }, answerTimeout))
        {
            return {uploader::Uploader::FileState::Failed, QStringLiteral("The file was not added")};
        }

        m_uploader->start();
        if (!QTest::qWaitFor([this]() { return !m_uploader->isRunning(); }, answerTimeout))
        {
            return {uploader::Uploader::FileState::Failed, QStringLiteral("The upload did not end")};
        }

        // A file that made it without a problem has left the list; the upload's outcome tells which way.
        if (m_uploader->count() == 0)
        {
            return {m_uploader->outcomeUploaded() == 1 ? uploader::Uploader::FileState::Uploaded
                                                       : uploader::Uploader::FileState::AlreadyThere,
                    QString()};
        }

        const QModelIndex row = m_uploader->index(0);
        return {row.data(uploader::Uploader::StateRole).value<uploader::Uploader::FileState>(),
                row.data(uploader::Uploader::MessageRole).toString()};
    }

    // As typed into the library's search field: every image found, in the library's order
    QList<server_client::Media> search(const QString& text)
    {
        m_library->search(text);
        QList<server_client::Media> images;
        if (!QTest::qWaitFor([this]() { return !m_library->isLoading(); }, answerTimeout))
        {
            return images;
        }

        for (int row = 0; row < m_library->count(); ++row)
        {
            images.append(*m_library->mediaAt(row));
        }

        return images;
    }

    QString libraryError() const
    {
        return m_library->errorMessage();
    }

    // As when a media tab with this query is current; search() then searches inside it.
    void setTabQuery(const QString& query)
    {
        m_library->setTabQuery(query);
    }

    // As in the Albums tab: the albums listed, as loaded
    QList<server_client::Album> albums()
    {
        m_albums->reload();
        QList<server_client::Album> albums;
        if (!QTest::qWaitFor([this]() { return !m_albums->isLoading(); }, answerTimeout))
        {
            return albums;
        }

        for (int row = 0; row < m_albums->count(); ++row)
        {
            albums.append(*m_albums->albumAt(row));
        }

        return albums;
    }

    // As the rename dialog does it: the name the server gave, or why it refused
    std::expected<QString, QString> renameAlbum(const QString& albumName, const QString& newName)
    {
        QSignalSpy renamed(m_albums.get(), &library::Albums::albumRenamed);
        QSignalSpy failed(m_albums.get(), &library::Albums::renameFailed);
        m_albums->renameAlbum(albumName, newName);
        if (!QTest::qWaitFor([&renamed, &failed]() { return !renamed.isEmpty() || !failed.isEmpty(); }, answerTimeout))
        {
            return std::unexpected(QStringLiteral("no answer"));
        }

        if (!failed.isEmpty())
        {
            return std::unexpected(failed.first().first().toString());
        }

        return renamed.first().at(1).toString();
    }

    // As a click on an album: its images, in the order the viewer steps through them
    QList<server_client::Media> openAlbum(const QString& albumName)
    {
        m_albumImages->openAlbum(albumName);
        QList<server_client::Media> images;
        if (!QTest::qWaitFor([this]() { return !m_albumImages->isLoading(); }, answerTimeout))
        {
            return images;
        }

        for (int row = 0; row < m_albumImages->count(); ++row)
        {
            images.append(*m_albumImages->mediaAt(row));
        }

        return images;
    }

    QString albumError() const
    {
        return m_albumImages->errorMessage();
    }

    // As in the viewer's footer: Edit Tags, then the change, then Save. The image as the server saved it.
    template <typename Change>
    std::optional<server_client::Media> editTags(const server_client::Media& image, Change change)
    {
        std::optional<server_client::Media> saved;
        const QMetaObject::Connection onSaved =
            QObject::connect(m_tagEditor.get(),
                             &tag_editor::TagEditor::saved,
                             [&saved](const server_client::Media& answer) { saved = answer; });
        m_tagEditor->setMedia(image);
        m_tagEditor->startEditing();
        if (change(*m_tagEditor))
        {
            m_tagEditor->save();
            if (!QTest::qWaitFor([&saved, this]() { return saved.has_value() || !m_tagEditor->isBusy(); },
                                 answerTimeout))
            {
                m_tagEditor->cancel();
            }
        }

        QObject::disconnect(onSaved);
        return saved;
    }

    QString tagEditorError() const
    {
        return m_tagEditor->errorMessage();
    }

    // As an older app saves them on its settings page, with a login of its own, ended afterwards: the server keeps them
    // for such apps. Empty once the server has them, else why not.
    QString saveHiddenFiltersAsAnOlderApp(const EndToEndServer& server, const QStringList& filters) const
    {
        QNetworkAccessManager network;
        const QString api = server.url.toString() + QStringLiteral("/api/v1");
        const auto send = [&network](const QByteArray& method,
                                     const QString& url,
                                     const QString& token,
                                     const QJsonObject& body) -> std::expected<QJsonObject, QString> {
            QNetworkRequest request{QUrl(url)};
            request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
            if (!token.isEmpty())
            {
                request.setRawHeader("Authorization", "Bearer " + token.toUtf8());
            }

            QNetworkReply* reply = network.sendCustomRequest(request, method, QJsonDocument(body).toJson());
            if (!QTest::qWaitFor([reply]() { return reply->isFinished(); }, answerTimeout))
            {
                reply->deleteLater();
                return std::unexpected(QStringLiteral("no answer"));
            }

            reply->deleteLater();
            const QByteArray answer = reply->readAll();
            if (reply->error() != QNetworkReply::NoError)
            {
                return std::unexpected(reply->errorString() + QLatin1Char(' ') + QString::fromUtf8(answer));
            }

            return QJsonDocument::fromJson(answer).object();
        };

        const auto login = send("POST",
                                api + QStringLiteral("/auth/tokens"),
                                {},
                                {{QStringLiteral("username"), m_username},
                                 {QStringLiteral("password"), server.password},
                                 {QStringLiteral("device_name"), QStringLiteral("older app")}});
        if (!login.has_value())
        {
            return login.error();
        }

        const QString token = login->value(QStringLiteral("token")).toString();
        const auto saved = send("PUT",
                                api + QStringLiteral("/preferences"),
                                token,
                                {{QStringLiteral("hidden_filters"), QJsonArray::fromStringList(filters)}});
        const auto ended = send("DELETE",
                                api + QStringLiteral("/auth/tokens/%1").arg(login->value(QStringLiteral("id")).toInt()),
                                token,
                                {});
        return !saved.has_value() ? saved.error() : !ended.has_value() ? ended.error() : QString();
    }

    // As the app does at its first login: the tabs made on this computer, and the server's hidden filters carried over
    // into the first media tab's filter. That filter, once done; nothing if it was not done.
    std::optional<QString> carryOverHiddenFilters()
    {
        library::LibraryTabs tabs(m_connection.settings());
        library::HiddenFilterCarryOver carryOver(&*m_connection, &tabs, m_connection.settings());
        if (!QTest::qWaitFor([this]() { return m_connection.settings()->hiddenFiltersCarriedOver(); }, answerTimeout))
        {
            return std::nullopt;
        }

        return tabs.at(0).query;  // Library, then Albums
    }

private:
    QTemporaryDir m_folder;  // the settings and the sample images
    AppConnection m_connection;
    std::shared_ptr<fakes::TrashCan> m_trashCan = std::make_shared<fakes::TrashCan>();
    std::unique_ptr<tag_editor::Namespaces> m_namespaces;
    std::unique_ptr<tag_editor::UploadTagEditor> m_uploadTagEditor;
    std::unique_ptr<uploader::Uploader> m_uploader;
    std::unique_ptr<library::Library> m_library;
    std::unique_ptr<library::Albums> m_albums;
    std::unique_ptr<library::Library> m_albumImages;
    std::unique_ptr<tag_editor::TagEditor> m_tagEditor;
    QString m_username;
};

}  // namespace photobook::e2e
