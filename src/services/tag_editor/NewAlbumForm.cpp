/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "NewAlbumForm.hpp"

#include <KLocalizedString>

#include "ErrorMessages.hpp"
#include "Namespaces.hpp"
#include "ServerClient.hpp"
#include "hlp/TagNames.hpp"

namespace photobook::tag_editor
{

namespace
{

const QString categoryNamespace = QStringLiteral("category");

}  // namespace

NewAlbumForm::NewAlbumForm(connection::Connection* connection, Namespaces* albumNamespaces, QObject* parent)
    : QObject(parent)
    , m_connection(connection)
    , m_albumNamespaces(albumNamespaces)
{
    connect(m_albumNamespaces, &Namespaces::changed, this, &NewAlbumForm::categoriesChanged);
}

void NewAlbumForm::start(const QString& typedName)
{
    ++m_checkNumber;
    m_tagTyped = false;
    m_category.clear();
    setName(typedName.trimmed());
    setBusy(false);
    setErrorMessage({});
    m_albumNamespaces->load();  // the categories the admin allows may have changed
}

void NewAlbumForm::confirm()
{
    if (m_busy)
    {
        return;
    }

    const std::expected<TagName, QString> tag = tagFromTypedName(albumNamespace, m_tag);
    if (!tag.has_value())
    {
        setErrorMessage(tag.error());
        return;
    }

    if (!tag->owner.isEmpty())  // albums have no owners
    {
        setErrorMessage(i18nc("@info %1 is a character",
                              "A tag name cannot contain '%1': it separates a tag from its owner.",
                              QString(ownerSeparator)));
        return;
    }

    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        setErrorMessage(i18nc("@info", "Not connected to the server."));
        return;
    }

    setErrorMessage({});
    setBusy(true);
    const int checkNumber = ++m_checkNumber;
    client->album(tag->name).then(
        this, [this, tag = tag->name, checkNumber](const server_client::Result<server_client::Album>& answer) {
            if (checkNumber != m_checkNumber)
            {
                return;
            }

            setBusy(false);
            if (answer.has_value())
            {
                setErrorMessage(i18nc("@info", "An album has this tag already."));
            }
            else if (answer.error().httpStatus != 404)
            {
                setErrorMessage(server_client::describeError(answer.error()));
            }
            else
            {
                Q_EMIT confirmed(tag, m_name.trimmed(), m_category);
            }
        });
}

QString NewAlbumForm::name() const
{
    return m_name;
}

void NewAlbumForm::setName(const QString& name)
{
    m_name = name;
    if (!m_tagTyped)
    {
        // As the server would write it: "Summer trip" is summer_trip. A name it refuses is shown as it is, to fix.
        const std::expected<TagName, QString> tag = tagFromTypedName(albumNamespace, name);
        m_tag = tag.has_value() ? tag->nameWithOwner() : name.trimmed();
    }

    Q_EMIT changed();
}

QString NewAlbumForm::tag() const
{
    return m_tag;
}

void NewAlbumForm::setTag(const QString& tag)
{
    m_tag = tag;
    m_tagTyped = true;
    Q_EMIT changed();
}

QString NewAlbumForm::category() const
{
    return m_category;
}

void NewAlbumForm::setCategory(const QString& category)
{
    m_category = category;
    Q_EMIT changed();
}

QStringList NewAlbumForm::categories() const
{
    const Namespaces::Info* info = m_albumNamespaces->find(categoryNamespace);
    if (info != nullptr && info->allowedValues.has_value())
    {
        return *info->allowedValues;
    }

    return m_albumNamespaces->knownValues(categoryNamespace);
}

bool NewAlbumForm::isBusy() const
{
    return m_busy;
}

QString NewAlbumForm::errorMessage() const
{
    return m_errorMessage;
}

void NewAlbumForm::setBusy(bool busy)
{
    if (busy != m_busy)
    {
        m_busy = busy;
        Q_EMIT busyChanged();
    }
}

void NewAlbumForm::setErrorMessage(const QString& message)
{
    if (message != m_errorMessage)
    {
        m_errorMessage = message;
        Q_EMIT errorMessageChanged();
    }
}

}  // namespace photobook::tag_editor
