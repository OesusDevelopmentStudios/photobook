/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <expected>

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

namespace photobook::tag_editor
{

// The namespace of a tag written without one: "summer" is "general:summer"
inline const QString generalNamespace = QStringLiteral("general");

inline const QString metaNamespace = QStringLiteral("meta");  // set by the server, from the files
inline const QString albumNamespace = QStringLiteral("album");
inline const QString ratingNamespace = QStringLiteral("rating");        // every item has one of its tags
inline const QString copyrightNamespace = QStringLiteral("copyright");  // its tags are the owners of other tags

// Between a tag's name and its owner's: "hero@sample_studio"
inline const QChar ownerSeparator = QLatin1Char('@');

struct TagName
{
    QString namespaceName;
    QString name;
    QString owner;  // empty: none. The same name with another owner is another tag.

    QString nameWithOwner() const;  // e.g. "hero@sample_studio", or "summer"
    QString text() const;           // e.g. "character:hero@sample_studio", or "general:summer"
    bool operator==(const TagName&) const = default;
};

// A name typed for a namespace, e.g. in that namespace's row, in the form the server saves it: "Sample Artist"
// in "author" is author:sample_artist, "Hero@Sample Studio" in "character" character:hero@sample_studio. A ':'
// is part of the name. Or why the server would refuse it: the same rules as the server's, so the user hears of a
// mistake before anything is sent. Which namespaces may have owners is left to the server.
std::expected<TagName, QString> tagFromTypedName(const QString& namespaceName, const QString& typedName);

// A tag as the server writes it, always with its namespace, e.g. "category:photo" or "character:hero@sample_studio"
TagName tagFromServer(const QString& text);

QList<TagName> tagNamesOf(const QStringList& texts);
QStringList textsOf(const QList<TagName>& tags);

// Of tags as the server writes them: those in the namespace, and those in others
QList<TagName> tagsIn(const QString& namespaceName, const QStringList& texts);
QStringList withoutNamespace(const QString& namespaceName, const QStringList& texts);

// A copyright tag stays on an item with one of these tags of its owner: the server puts it there.
bool isHeldByOwner(const TagName& tag, const QList<TagName>& tags);

// An item's tags after a change, worked out as the server does: removals first, then additions; in a
// single-value namespace an added tag replaces the one there.
QList<TagName> tagsAfterChange(const QList<TagName>& current,
                               const QList<TagName>& additions,
                               const QList<TagName>& removals,
                               const QSet<QString>& singleValueNamespaces);

}  // namespace photobook::tag_editor
