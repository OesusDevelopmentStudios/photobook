/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "hlp/CameraText.hpp"

#include <QRegularExpression>

namespace photobook::viewer
{

QString cameraText(const QString& make, const QString& model)
{
    if (make.isEmpty() || model.isEmpty())
    {
        return make + model;
    }

    // The first word is enough: "LG Electronics" makes the "LG-K420".
    if (model.startsWith(make.section(u' ', 0, 0), Qt::CaseInsensitive))
    {
        return model;
    }

    // "samsung", but not "myPhone"
    const QString maker = make == make.toLower() ? make.left(1).toUpper() + make.mid(1) : make;
    return maker + u' ' + model;
}

bool isFirmware(const QString& software)
{
    // One code, e.g. "S928BXXU3AXH7", "EVA-L09C432B504" or "17.5.1"; a program's name has small letters.
    static const QRegularExpression code(QStringLiteral("^[A-Z0-9._-]*[0-9][A-Z0-9._-]*$"));
    // Android's own builds, e.g. "vince-user 8.1.0 … release-keys"
    static const QRegularExpression androidBuild(QStringLiteral("\\b(release|test|dev)-keys$"));
    return code.match(software).hasMatch() || androidBuild.match(software).hasMatch();
}

}  // namespace photobook::viewer
