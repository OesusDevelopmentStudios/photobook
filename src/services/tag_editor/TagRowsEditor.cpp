/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "TagRowsEditor.hpp"

#include <algorithm>
#include <utility>

#include <KLocalizedString>

#include "ErrorMessages.hpp"
#include "Namespaces.hpp"
#include "ServerClient.hpp"
#include "hlp/TagNames.hpp"
#include "impl/NamespaceRows.hpp"

namespace photobook::tag_editor
{

TagRowsEditor::TagRowsEditor(connection::Connection* connection,
                             Namespaces* namespaces,
                             QObject* parent,
                             TagSuggestions::Purpose purpose)
    : QObject(parent)
    , m_connection(connection)
    , m_suggestions(std::make_unique<TagSuggestions>(connection, purpose))
    , m_namespaces(namespaces)
    , m_rows(std::make_unique<NamespaceRows>())
{
    connect(m_namespaces, &Namespaces::changed, this, [this]() { updateRows(); });
}

TagRowsEditor::~TagRowsEditor() = default;

bool TagRowsEditor::isBusy() const
{
    return m_busy;
}

QAbstractListModel* TagRowsEditor::namespaceRows() const
{
    return m_rows.get();
}

QString TagRowsEditor::errorMessage() const
{
    return m_errorMessage;
}

TagSuggestions* TagRowsEditor::suggestions() const
{
    return m_suggestions.get();
}

Namespaces& TagRowsEditor::namespaces() const
{
    return *m_namespaces;
}

NamespaceRows& TagRowsEditor::rowsModel() const
{
    return *m_rows;
}

void TagRowsEditor::setBusy(bool busy)
{
    if (busy != m_busy)
    {
        m_busy = busy;
        Q_EMIT busyChanged();
    }
}

void TagRowsEditor::setErrorMessage(const QString& message)
{
    if (message != m_errorMessage)
    {
        m_errorMessage = message;
        Q_EMIT errorMessageChanged();
    }
}

bool TagRowsEditor::addNewAlbum(const QString& tag, const QString& name, const QString& category)
{
    const QStringList tags = category.isEmpty() ? QStringList() : QStringList{QStringLiteral("category:") + category};
    m_newAlbums.insert(tag, {.tag = tag, .name = name.trimmed(), .tags = tags});
    if (!addTag(albumNamespace, tag))
    {
        m_newAlbums.remove(tag);
        return false;
    }

    return true;
}

void TagRowsEditor::setTypedName(const QString& namespaceName, const QString& text)
{
    if (m_typedNames.value(namespaceName) == text)
    {
        return;
    }

    m_typedNames.insert(namespaceName, text);
    m_suggestions->setNamespaceName(namespaceName);
    m_suggestions->setTypedText(text);
    announceHasChanges();
}

QString TagRowsEditor::typedName(const QString& namespaceName) const
{
    return m_typedNames.value(namespaceName);
}

std::optional<TagName> TagRowsEditor::checkedTag(const QString& namespaceName, const QString& typedName)
{
    const std::expected<TagName, QString> tag = tagFromTypedName(namespaceName, typedName);
    if (!tag.has_value())
    {
        setErrorMessage(tag.error());
        return std::nullopt;
    }

    if (const std::optional<QString> problem = m_namespaces->notAllowedProblem(namespaceName, tag->name))
    {
        setErrorMessage(*problem);
        return std::nullopt;
    }

    return *tag;
}

bool TagRowsEditor::hasTypedNames() const
{
    return std::ranges::any_of(m_typedNames, [](const QString& text) { return !text.trimmed().isEmpty(); });
}

bool TagRowsEditor::addTypedNames()
{
    const QHash<QString, QString> typedNames = m_typedNames;
    for (auto typed = typedNames.cbegin(); typed != typedNames.cend(); ++typed)
    {
        if (!typed.value().trimmed().isEmpty() && !addTag(typed.key(), typed.value()))
        {
            return false;
        }
    }

    return true;
}

void TagRowsEditor::forgetTypedName(const QString& namespaceName)
{
    if (m_typedNames.remove(namespaceName) > 0)
    {
        m_suggestions->setTypedText({});
        Q_EMIT typedNamesChanged();
        announceHasChanges();
    }
}

void TagRowsEditor::clearTypedNames()
{
    if (!m_typedNames.isEmpty())
    {
        m_typedNames.clear();
        Q_EMIT typedNamesChanged();
    }

    m_suggestions->setTypedText({});
}

void TagRowsEditor::announceHasChanges()
{
    const bool changes = hasChanges();
    if (changes != m_hadChanges)
    {
        m_hadChanges = changes;
        Q_EMIT hasChangesChanged();
    }
}

bool TagRowsEditor::mayAddNow(const TagName& tag, const QString& typedName)
{
    if (m_namespaces->kind() != Namespaces::Kind::Media || tag.namespaceName != albumNamespace ||
        m_newAlbums.contains(tag.name) || m_knownAlbums.contains(tag.name))
    {
        return true;
    }

    checkAlbum(tag, typedName);
    return false;
}

void TagRowsEditor::checkAlbum(const TagName& tag, const QString& typedName)
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        setErrorMessage(i18nc("@info", "Not connected to the server."));
        return;
    }

    m_checkingAlbum = true;
    const int checkNumber = ++m_albumCheckNumber;
    const QString typedBefore = this->typedName(albumNamespace);
    client->album(tag.name).then(
        this,
        [this, tag, typedName, typedBefore, checkNumber](const server_client::Result<server_client::Album>& answer) {
            if (checkNumber != m_albumCheckNumber)
            {
                return;  // asked again since
            }

            m_checkingAlbum = false;
            const std::function<void()> next = std::exchange(m_onceAdded, {});
            if (next)
            {
                setBusy(false);  // addTag() waits for that
            }

            if (answer.has_value())
            {
                m_knownAlbums.insert(tag.name);
            }

            if (this->typedName(albumNamespace) != typedBefore)
            {
                return;  // the user went on typing: what they asked for is no longer what is typed
            }

            if (!answer.has_value())
            {
                setErrorMessage(answer.error().httpStatus == 404 ? i18nc("@info", "There is no such album.")
                                                                 : server_client::describeError(answer.error()));
                return;
            }

            if (addTag(albumNamespace, typedName) && next)
            {
                next();
            }
        });
}

void TagRowsEditor::continueOnceAdded(std::function<void()> next)
{
    m_onceAdded = std::move(next);
    setBusy(true);
}

bool TagRowsEditor::isCheckingAlbum() const
{
    return m_checkingAlbum;
}

QFuture<server_client::Result<void>> TagRowsEditor::createNewAlbums(const QStringList& additions)
{
    const auto next = std::ranges::find_if(m_newAlbums, [&additions](const server_client::NewAlbum& album) {
        return additions.contains(TagName{albumNamespace, album.tag, {}}.text());
    });
    if (next == m_newAlbums.end())
    {
        return QtFuture::makeReadyValueFuture(server_client::Result<void>());
    }

    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        server_client::ApiError notConnected;
        notConnected.code = server_client::networkErrorCode;
        return QtFuture::makeReadyValueFuture(server_client::Result<void>(std::unexpected(notConnected)));
    }

    const server_client::NewAlbum album = *next;
    return client->createAlbum(album)
        .then(this,
              [this, album, additions](const server_client::Result<server_client::Album>& made) {
                  if (!made.has_value())
                  {
                      return QtFuture::makeReadyValueFuture(server_client::Result<void>(std::unexpected(made.error())));
                  }

                  // Made: should sending the changes fail, saving again must not make it twice.
                  m_newAlbums.remove(album.tag);
                  m_knownAlbums.insert(album.tag);
                  return createNewAlbums(additions);
              })
        .unwrap();
}

void TagRowsEditor::forgetNewAlbumsNotIn(const QStringList& additions)
{
    m_newAlbums.removeIf([&additions](const std::pair<const QString&, server_client::NewAlbum&>& entry) {
        return !additions.contains(TagName{albumNamespace, entry.first, {}}.text());
    });
}

void TagRowsEditor::forgetAlbums()
{
    m_newAlbums.clear();
    m_knownAlbums.clear();
    ++m_albumCheckNumber;
    m_checkingAlbum = false;
    if (std::exchange(m_onceAdded, {}))
    {
        setBusy(false);
    }
}

}  // namespace photobook::tag_editor
