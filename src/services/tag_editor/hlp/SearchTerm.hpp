/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>
#include <vector>

#include <QDate>
#include <QList>
#include <QSet>
#include <QString>

#include "hlp/TagNames.hpp"

namespace photobook::tag_editor
{

// Search fields that use the namespace syntax and match the date a photo was taken, e.g. "year:2025"
inline const QSet<QString> searchDateFields{QStringLiteral("year"), QStringLiteral("month"), QStringLiteral("date")};

// One term of the search language, e.g. a hidden filter such as "rating:private|restricted".
class SearchTerm
{
public:
    struct Node
    {
        enum class Kind
        {
            Tag,   // a tag, or every tag of the namespace whose name starts with `name` ("" means any)
            Date,  // taken on a day from `firstDay` to `lastDay`
            Not,
            All,
            AnyOf,
        };

        Kind kind = Kind::All;
        TagName tag;
        bool anyNameStarting = false;
        QDate firstDay;
        QDate lastDay;
        std::vector<Node> operands;
    };

    // Nothing if the text is not one valid term
    static std::optional<SearchTerm> parse(const QString& text, const QSet<QString>& namespaceNames);

private:
    explicit SearchTerm(Node root);

    Node m_root;
};

}  // namespace photobook::tag_editor
