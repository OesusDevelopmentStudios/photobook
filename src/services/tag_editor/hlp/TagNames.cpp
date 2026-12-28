/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "hlp/TagNames.hpp"

#include <algorithm>
#include <optional>

#include <KLocalizedString>
#include <QRegularExpression>

namespace
{

constexpr int maximumNameLength = 100;  // in characters, as the server counts them

// Tag names can become folder names on the server, so no path separators.
const QString pathCharacters = QStringLiteral("/\\");
const QString searchOperators = QStringLiteral(",|()*");

enum class Part
{
    Name,
    Owner,
};

std::optional<QString> problemWith(const QString& name, Part part)
{
    const bool owner = part == Part::Owner;
    if (name.isEmpty())
    {
        return owner ? i18nc("@info", "An owner's name cannot be empty.")
                     : i18nc("@info", "A tag name cannot be empty.");
    }

    if (name == QLatin1String(".") || name == QLatin1String(".."))
    {
        return owner ? i18nc("@info", "An owner's name cannot be '.' or '..'.")
                     : i18nc("@info", "A tag name cannot be '.' or '..'.");
    }

    const QList<uint> characters = name.toUcs4();
    for (const uint character : characters)
    {
        const QString text = QString::fromUcs4(reinterpret_cast<const char32_t*>(&character), 1);
        if (pathCharacters.contains(text))
        {
            return owner ? i18nc("@info %1 is a character", "An owner's name cannot contain '%1'.", text)
                         : i18nc("@info %1 is a character", "A tag name cannot contain '%1'.", text);
        }

        if (searchOperators.contains(text))
        {
            return owner ? i18nc("@info %1 is a character",
                                 "An owner's name cannot contain '%1': it is a search operator.",
                                 text)
                         : i18nc("@info %1 is a character",
                                 "A tag name cannot contain '%1': it is a search operator.",
                                 text);
        }

        if (text == photobook::tag_editor::ownerSeparator)
        {
            return owner ? i18nc("@info %1 is a character",
                                 "An owner's name cannot contain '%1': it separates a tag from its owner.",
                                 text)
                         : i18nc("@info %1 is a character",
                                 "A tag name cannot contain '%1': it separates a tag from its owner.",
                                 text);
        }

        if (QChar::category(static_cast<char32_t>(character)) == QChar::Other_Control)
        {
            return owner ? i18nc("@info", "An owner's name cannot contain control characters.")
                         : i18nc("@info", "A tag name cannot contain control characters.");
        }
    }

    if (name.startsWith(QLatin1Char('-')))
    {
        return owner ? i18nc("@info", "An owner's name cannot start with '-': it means NOT in a search.")
                     : i18nc("@info", "A tag name cannot start with '-': it means NOT in a search.");
    }

    if (characters.size() > maximumNameLength)
    {
        return owner ? i18nc("@info", "An owner's name can have at most %1 characters.", maximumNameLength)
                     : i18nc("@info", "A tag name can have at most %1 characters.", maximumNameLength);
    }

    return std::nullopt;
}

// As the server normalizes a typed name: "Sample Artist" is sample_artist
QString normalized(const QString& typed)
{
    static const QRegularExpression spaces(QStringLiteral(" +"));
    return typed.normalized(QString::NormalizationForm_C).trimmed().toLower().replace(spaces, QStringLiteral("_"));
}

// "hero@sample_studio" is {"hero", "sample_studio"}; without an owner, the owner is empty and there is no separator.
struct NameAndOwner
{
    QString name;
    QString owner;
    bool hasSeparator = false;
};

NameAndOwner splitOwner(const QString& text)
{
    const qsizetype separator = text.indexOf(photobook::tag_editor::ownerSeparator);
    if (separator < 0)
    {
        return {text, {}, false};
    }

    return {text.left(separator), text.mid(separator + 1), true};
}

}  // namespace

namespace photobook::tag_editor
{

QString TagName::nameWithOwner() const
{
    return owner.isEmpty() ? name : name + ownerSeparator + owner;
}

QString TagName::text() const
{
    return namespaceName + QLatin1Char(':') + nameWithOwner();
}

std::expected<TagName, QString> tagFromTypedName(const QString& namespaceName, const QString& typedName)
{
    const NameAndOwner typed = splitOwner(typedName);
    const QString name = normalized(typed.name);
    if (const std::optional<QString> problem = problemWith(name, Part::Name))
    {
        return std::unexpected(*problem);
    }

    const QString owner = normalized(typed.owner);
    if (typed.hasSeparator)
    {
        if (const std::optional<QString> problem = problemWith(owner, Part::Owner))
        {
            return std::unexpected(*problem);
        }
    }

    return TagName{namespaceName, name, owner};
}

TagName tagFromServer(const QString& text)
{
    const qsizetype colon = text.indexOf(QLatin1Char(':'));
    const NameAndOwner nameAndOwner = splitOwner(colon < 0 ? text : text.mid(colon + 1));
    return {colon < 0 ? generalNamespace : text.left(colon), nameAndOwner.name, nameAndOwner.owner};
}

QList<TagName> tagNamesOf(const QStringList& texts)
{
    QList<TagName> tags;
    for (const QString& text : texts)
    {
        tags.append(tagFromServer(text));
    }

    return tags;
}

QStringList textsOf(const QList<TagName>& tags)
{
    QStringList texts;
    for (const TagName& tag : tags)
    {
        texts.append(tag.text());
    }

    return texts;
}

QList<TagName> tagsIn(const QString& namespaceName, const QStringList& texts)
{
    QList<TagName> tags = tagNamesOf(texts);
    tags.removeIf([&](const TagName& tag) { return tag.namespaceName != namespaceName; });
    return tags;
}

QStringList withoutNamespace(const QString& namespaceName, const QStringList& texts)
{
    QStringList others = texts;
    others.removeIf([&](const QString& text) { return tagFromServer(text).namespaceName == namespaceName; });
    return others;
}

bool isHeldByOwner(const TagName& tag, const QList<TagName>& tags)
{
    return tag.namespaceName == copyrightNamespace &&
           std::ranges::any_of(tags, [&tag](const TagName& other) { return other.owner == tag.name; });
}

QList<TagName> tagsAfterChange(const QList<TagName>& current,
                               const QList<TagName>& additions,
                               const QList<TagName>& removals,
                               const QSet<QString>& singleValueNamespaces)
{
    QList<TagName> tags;
    for (const TagName& tag : current)
    {
        if (!removals.contains(tag))
        {
            tags.append(tag);
        }
    }

    for (const TagName& added : additions)
    {
        if (singleValueNamespaces.contains(added.namespaceName))
        {
            tags.removeIf([&](const TagName& tag) { return tag.namespaceName == added.namespaceName; });
        }

        if (!tags.contains(added))
        {
            tags.append(added);
        }
    }

    return tags;
}

}  // namespace photobook::tag_editor
