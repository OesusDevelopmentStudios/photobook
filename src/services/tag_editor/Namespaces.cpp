/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Namespaces.hpp"

#include <algorithm>
#include <iterator>

#include <KLocalizedString>

#include "hlp/TagNames.hpp"

namespace
{

// The tags offered in a dropdown without a fixed list: the most used ones
constexpr int knownValueCount = 50;

QList<photobook::tag_editor::Namespaces::Info> builtinInfos(photobook::tag_editor::Namespaces::Kind kind)
{
    if (kind == photobook::tag_editor::Namespaces::Kind::Albums)
    {
        return {
            {QStringLiteral("category"), true, true, std::nullopt},
            {QStringLiteral("general"), false, true, std::nullopt},
            {QStringLiteral("copyright"), false, true, std::nullopt},
        };
    }

    return {
        {QStringLiteral("category"), true, true, std::nullopt},
        {QStringLiteral("author"), false, true, std::nullopt},
        {QStringLiteral("character"), false, true, std::nullopt},
        {QStringLiteral("rating"), true, true, std::nullopt},
        {QStringLiteral("album"), false, true, std::nullopt},
        {QStringLiteral("general"), false, true, std::nullopt},
    };
}

}  // namespace

namespace photobook::tag_editor
{

bool Namespaces::Info::hasDropdown() const
{
    return singleValue && builtin;
}

Namespaces::Namespaces(connection::Connection* connection, Kind kind, QObject* parent)
    : QObject(parent)
    , m_connection(connection)
    , m_kind(kind)
    , m_infos(builtinInfos(kind))
{
    connect(m_connection, &connection::Connection::stateChanged, this, &Namespaces::loadAtLogin);
    loadAtLogin();
}

void Namespaces::load()
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        return;
    }

    const int loadNumber = ++m_loadNumber;  // an answer to an earlier load is dropped
    QFuture<server_client::Result<QList<server_client::Namespace>>> asked =
        m_kind == Kind::Albums ? client->albumNamespaces() : client->namespaces();
    asked.then(this, [this, loadNumber](const server_client::Result<QList<server_client::Namespace>>& answer) {
        if (!answer.has_value() || loadNumber != m_loadNumber)
        {
            return;  // those known so far stay
        }

        m_infos.clear();
        for (const server_client::Namespace& info : *answer)
        {
            m_infos.append({info.name, info.singleValue, info.isBuiltin, info.allowedValues, info.userEditable});
        }

        loadKnownValues();
        Q_EMIT changed();
    });
}

Namespaces::Kind Namespaces::kind() const
{
    return m_kind;
}

const QList<Namespaces::Info>& Namespaces::all() const
{
    return m_infos;
}

QList<Namespaces::Info> Namespaces::editable() const
{
    QList<Info> editable;
    std::ranges::copy_if(m_infos, std::back_inserter(editable), &Info::userEditable);
    return editable;
}

QList<Namespaces::Info> Namespaces::serverSet() const
{
    QList<Info> serverSet;
    std::ranges::copy_if(m_infos, std::back_inserter(serverSet), [](const Info& info) { return !info.userEditable; });
    return serverSet;
}

const Namespaces::Info* Namespaces::find(const QString& name) const
{
    const auto found = std::ranges::find(m_infos, name, &Info::name);
    return found == m_infos.end() ? nullptr : &*found;
}

QSet<QString> Namespaces::names() const
{
    QSet<QString> names;
    for (const Info& info : m_infos)
    {
        names.insert(info.name);
    }

    return names;
}

QSet<QString> Namespaces::singleValueNames() const
{
    QSet<QString> names;
    for (const Info& info : m_infos)
    {
        if (info.singleValue)
        {
            names.insert(info.name);
        }
    }

    return names;
}

QStringList Namespaces::knownValues(const QString& name) const
{
    return m_knownValues.value(name);
}

std::optional<QString> Namespaces::notAllowedProblem(const QString& namespaceName, const QString& name) const
{
    const Info* info = find(namespaceName);
    if (info == nullptr || !info->allowedValues.has_value() || info->allowedValues->contains(name))
    {
        return std::nullopt;
    }

    return i18nc("@info %1 is a namespace, %2 a list of names",
                 "A %1 tag can only be one of: %2",
                 namespaceName,
                 info->allowedValues->join(QStringLiteral(", ")));
}

void Namespaces::loadAtLogin()
{
    if (m_connection->state() == connection::Connection::State::LoggedIn)
    {
        m_knownValues.clear();  // another user may see other values
        load();
    }
}

void Namespaces::loadKnownValues()
{
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        return;
    }

    for (const Info& info : m_infos)
    {
        if (!info.hasDropdown() || info.allowedValues.has_value())
        {
            continue;
        }

        client->tags({}, info.name, knownValueCount)
            .then(this,
                  [this, name = info.name, loadNumber = m_loadNumber](
                      const server_client::Result<QList<server_client::TagCount>>& answer) {
                      if (!answer.has_value() || loadNumber != m_loadNumber)
                      {
                          return;
                      }

                      QStringList names;
                      for (const server_client::TagCount& known : *answer)
                      {
                          names.append(tagFromServer(known.tag).nameWithOwner());
                      }

                      m_knownValues.insert(name, names);
                      Q_EMIT changed();
                  });
    }
}

}  // namespace photobook::tag_editor
