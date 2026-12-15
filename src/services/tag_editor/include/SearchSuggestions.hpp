/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include <QObject>
#include <QString>

#include "Connection.hpp"
#include "TagSuggestions.hpp"

namespace photobook::tag_editor
{

class Namespaces;

// Tags for the library's search field: suggestions for the tag under the cursor, e.g. ratings for the "p" of
// "rating:private|p", and the search with a chosen one in its place. Tags that hidden filters hide are
// suggested too: searching for them is the way to see them. Dates ("year:20") get none.
class SearchSuggestions : public QObject
{
    Q_OBJECT

    Q_PROPERTY(photobook::tag_editor::TagSuggestions* suggestions READ suggestions CONSTANT)

public:
    SearchSuggestions(connection::Connection* connection, Namespaces* namespaces, QObject* parent = nullptr);
    ~SearchSuggestions() override;

    TagSuggestions* suggestions() const;

    Q_INVOKABLE void setTypedSearch(const QString& text, int cursorPosition);

    // Puts the suggestion of the row in place of the tag under the cursor; completed() gives the new search.
    // Nothing more is suggested until the search is typed on.
    Q_INVOKABLE void choose(int row);

Q_SIGNALS:
    void completed(const QString& text, int cursorPosition);

private:
    void suggestForTypedSearch();

    std::unique_ptr<TagSuggestions> m_suggestions;
    Namespaces* m_namespaces;  // a prefix may name a custom namespace
    QString m_text;
    int m_cursorPosition = 0;
    bool m_chosen = false;  // and the search is not typed on yet
};

}  // namespace photobook::tag_editor
