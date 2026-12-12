/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QByteArray>
#include <QString>

namespace photobook::utils
{

// A development build (CMake option PHOTOBOOK_DEVEL) is a separate app, Photobook Dev, with an identity of its own.

// Reverse-DNS application ID. Used as the Flatpak app ID, the .desktop file name (the window manager
// uses it to find the app icon) and the keyring entry of the login token.
extern const QString applicationId;

// Short internal name, also the executable's: config file (photobookrc), cache and data folders.
extern const QString applicationComponentName;

// The same in a development build, so that both use one translation catalogue (photobook.mo).
inline const QByteArray translationDomain = QByteArrayLiteral("photobook");

// The URI of the user interface's QML module (photobook_ui in src/CMakeLists.txt); the same in a development build.
inline const QString qmlModuleUri = QStringLiteral("io.github.oesusdevelopmentstudios.photobook");

// Used for D-Bus names. KAboutData defaults to kde.org, which would be wrong for a project outside KDE.
inline const QByteArray organizationDomain = QByteArrayLiteral("oesusdevelopmentstudios.github.io");

// Call once, right after the QCoreApplication is created and before any i18n() call.
void registerApplicationIdentity();

}  // namespace photobook::utils
