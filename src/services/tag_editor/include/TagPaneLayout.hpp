/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QObject>
#include <QStringList>

#include "Settings.hpp"

namespace photobook::tag_editor
{

// A tag pane as the user left it, the viewer's or the Album Overview's, kept between runs: open or not, and which
// namespaces' sections are folded to their heading. A folded namespace stays folded for every item, also while editing.
class TagPaneLayout : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool open READ isOpen WRITE setOpen NOTIFY openChanged)
    Q_PROPERTY(QStringList foldedNamespaces READ foldedNamespaces NOTIFY foldedNamespacesChanged)

public:
    using Pane = settings::Settings::TagPane;

    TagPaneLayout(settings::Settings* settings, Pane pane, QObject* parent = nullptr);

    bool isOpen() const;  // open at first
    void setOpen(bool open);

    QStringList foldedNamespaces() const;  // none at first
    bool isFolded(const QString& namespaceName) const;
    Q_INVOKABLE void setFolded(const QString& namespaceName, bool folded);

Q_SIGNALS:
    void openChanged();
    void foldedNamespacesChanged();

private:
    settings::Settings* m_settings;
    Pane m_pane;
    bool m_open;
    QStringList m_foldedNamespaces;
};

}  // namespace photobook::tag_editor
