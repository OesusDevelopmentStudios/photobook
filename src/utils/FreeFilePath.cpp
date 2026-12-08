/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "FreeFilePath.hpp"

#include <QDir>
#include <QFileInfo>

namespace photobook::utils
{

namespace
{

bool isTaken(const QString& path)
{
    const QFileInfo file(path);
    return file.exists() || file.isSymLink();  // a link counts even when its target is gone
}

}  // namespace

QString freeFilePath(const QString& folder, const QString& name)
{
    const QDir dir(folder);
    const QFileInfo parts(name);
    for (int number = 1;; ++number)
    {
        QString candidate = name;
        if (number > 1)
        {
            candidate =
                parts.suffix().isEmpty()
                    ? QStringLiteral("%1 (%2)").arg(name).arg(number)
                    : QStringLiteral("%1 (%2).%3").arg(parts.completeBaseName()).arg(number).arg(parts.suffix());
        }

        const QString path = dir.filePath(candidate);
        if (!isTaken(path) && !isTaken(path + QStringLiteral(".part")))
        {
            return path;
        }
    }
}

}  // namespace photobook::utils
