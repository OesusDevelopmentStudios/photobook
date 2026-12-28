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
#include <QList>
#include <QRandomGenerator>
#include <QSignalSpy>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "AlbumEditor.hpp"
#include "Albums.hpp"
#include "ApiTypes.hpp"
#include "BulkAlbumEditor.hpp"
#include "Library.hpp"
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

    // What the New Album window is given
    struct NewAlbum
    {
        QString tag;
        QString name;
        QString category;
    };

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
        , m_albumNamespaces(
              std::make_unique<tag_editor::Namespaces>(&*m_connection, tag_editor::Namespaces::Kind::Albums))
        , m_albumEditor(
              std::make_unique<tag_editor::AlbumEditor>(&*m_connection, m_albumNamespaces.get(), m_namespaces.get()))
        , m_bulkAlbumEditor(std::make_unique<tag_editor::BulkAlbumEditor>(
              &*m_connection, m_albumNamespaces.get(), m_namespaces.get()))
    {}

    bool logIn(const EndToEndServer& server, const QString& username)
    {
        return m_connection.logIn(server, username, server.password);
    }

    connection::Connection& connection()
    {
        return *m_connection;
    }

    // As the editors know them: until the server's list arrives after the login, only the built-in ones
    const tag_editor::Namespaces& namespaces() const
    {
        return *m_namespaces;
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

    // As a drawing program saves it, with its name in the PNG's text
    QString newSampleDrawing(const QString& stem, const QString& software)
    {
        const QString filePath = newSampleImage(stem);
        QImage drawing(filePath);
        drawing.setText(QStringLiteral("Software"), software);
        return drawing.save(filePath) ? filePath : QString();
    }

    // The upload page's steps: the tags typed into their rows, a new album from its window, the file added, Start
    std::pair<uploader::Uploader::FileState, QString>
    upload(const QString& filePath, const QList<TypedTag>& tags, const std::optional<NewAlbum>& newAlbum = {})
    {
        m_uploader->clear();
        m_uploadTagEditor->clear();
        m_uploadTagEditor->load();
        // Typed and Enter: an album is added once the server has said it exists, and its field empties then.
        for (const auto& [namespaceName, typedName] : tags)
        {
            m_uploadTagEditor->setTypedName(namespaceName, typedName);
            m_uploadTagEditor->addTag(namespaceName, typedName);
            const auto settled = [this, namespaceName]() {
                return m_uploadTagEditor->typedName(namespaceName).isEmpty() ||
                       !m_uploadTagEditor->errorMessage().isEmpty();
            };
            if (!QTest::qWaitFor(settled, answerTimeout) || !m_uploadTagEditor->errorMessage().isEmpty())
            {
                return {uploader::Uploader::FileState::Failed, m_uploadTagEditor->errorMessage()};
            }
        }

        if (newAlbum.has_value() && !m_uploadTagEditor->addNewAlbum(newAlbum->tag, newAlbum->name, newAlbum->category))
        {
            return {uploader::Uploader::FileState::Failed, m_uploadTagEditor->errorMessage()};
        }

        m_uploader->addFiles({QUrl::fromLocalFile(filePath)});
        if (!QTest::qWaitFor([this]() { return m_uploader->waitingCount() == 1; }, answerTimeout))
        {
            return {uploader::Uploader::FileState::Failed, QStringLiteral("The file was not added")};
        }

        // New albums are made first: the upload runs only then.
        QSignalSpy finished(m_uploader.get(), &uploader::Uploader::finished);
        m_uploader->start();
        const auto ended = [this, &finished]() {
            return finished.count() > 0 || (!m_uploader->isRunning() && !m_uploadTagEditor->isBusy());
        };
        if (!QTest::qWaitFor(ended, answerTimeout))
        {
            return {uploader::Uploader::FileState::Failed, QStringLiteral("The upload did not end")};
        }

        if (finished.count() == 0)
        {
            return {uploader::Uploader::FileState::Failed, m_uploadTagEditor->errorMessage()};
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
        m_library->showTab(query, m_library->searchText(), m_library->order());
    }

    tag_editor::BulkAlbumEditor& bulkAlbumEditor()
    {
        return *m_bulkAlbumEditor;
    }

    // As an album tab's filter: the albums() searched inside it
    void setAlbumTabQuery(const QString& query)
    {
        m_albums->showTab(query, m_albums->searchText(), m_albums->sort());
    }

    // As an album tab shows them: what the search finds inside it, in this sort
    QList<server_client::Album> albums(const QString& search = {},
                                       library::Albums::Sort sort = library::Albums::Sort::RecentlyChanged)
    {
        m_albums->setSort(sort);
        m_albums->search(search);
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

    // As the Album Overview's sidebar does it: the tag the server gave, or why it refused
    std::expected<QString, QString> renameAlbum(const QString& albumTag, const QString& newTag)
    {
        tag_editor::AlbumEditor& editor = albumEditor(albumTag);
        editor.startEditing();
        editor.setNewTag(newTag);
        editor.save();
        if (!QTest::qWaitFor([&editor]() { return !editor.isBusy(); }, answerTimeout))
        {
            return std::unexpected(QStringLiteral("no answer"));
        }

        return editor.isEditing() ? std::expected<QString, QString>(std::unexpected(editor.errorMessage()))
                                  : editor.albumTag();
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

    // The editor with the album in it, as the Album Overview has it; editing nothing yet
    tag_editor::AlbumEditor& albumEditor(const QString& albumTag)
    {
        m_albumEditor->openAlbum(albumTag);
        (void)QTest::qWaitFor([this]() { return m_albumEditor->canEdit() || !m_albumEditor->errorMessage().isEmpty(); },
                              answerTimeout);
        return *m_albumEditor;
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
    std::unique_ptr<tag_editor::Namespaces> m_albumNamespaces;
    std::unique_ptr<tag_editor::AlbumEditor> m_albumEditor;
    std::unique_ptr<tag_editor::BulkAlbumEditor> m_bulkAlbumEditor;
};

}  // namespace photobook::e2e
