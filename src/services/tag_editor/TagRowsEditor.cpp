/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "TagRowsEditor.hpp"

#include <algorithm>

#include "Namespaces.hpp"
#include "hlp/TagNames.hpp"
#include "impl/NamespaceRows.hpp"

namespace photobook::tag_editor
{

TagRowsEditor::TagRowsEditor(connection::Connection* connection,
                             Namespaces* namespaces,
                             QObject* parent,
                             TagSuggestions::Purpose purpose)
    : QObject(parent)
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

}  // namespace photobook::tag_editor
