# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

cmake_minimum_required(VERSION 3.25)

project(photobook VERSION 0.4.0 LANGUAGES CXX)

# C++23 is well supported by the GCC in the KDE Flatpak SDK. Set before KDECompilerSettings is included,
# so that ECM does not pick its own default.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# For editors (clangd, cpptools): the exact include paths and flags.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Oldest versions we support. The KDE Flatpak runtime we target provides newer ones.
set(QT_MIN_VERSION "6.8.0")
set(KF_MIN_VERSION "6.21.0")  # 6.21: KI18n.i18n*() in QML, checkable by qmllint

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMFindQmlModule)
include(FeatureSummary)

# Warnings are errors during development. Packaging (e.g. Flatpak) turns this off, because a newer
# compiler in the runtime can add new warnings and must not break a release build.
option(PHOTOBOOK_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)
if(PHOTOBOOK_WARNINGS_AS_ERRORS)
    add_compile_options(-Werror)
endif()

# Deprecations from newer Frameworks than KF_MIN_VERSION do not warn: the code must still build with that version, where
# their replacements may not exist yet.
add_compile_definitions(KF_DEPRECATED_WARNINGS_SINCE=0x061500)  # 6.21

# ON builds "Photobook Dev", a separate app with its own ID, settings and login, installed beside the released one.
option(PHOTOBOOK_DEVEL "Build the separate development app, Photobook Dev" OFF)
if(PHOTOBOOK_DEVEL)
    set(PHOTOBOOK_APP_ID "io.github.oesusdevelopmentstudios.photobook.Devel")
    set(PHOTOBOOK_EXECUTABLE "photobook-dev")
    set(PHOTOBOOK_DISPLAY_NAME "Photobook Dev")
else()
    set(PHOTOBOOK_APP_ID "io.github.oesusdevelopmentstudios.photobook")
    set(PHOTOBOOK_EXECUTABLE "photobook")
    set(PHOTOBOOK_DISPLAY_NAME "Photobook")
endif()
add_feature_info(PHOTOBOOK_DEVEL PHOTOBOOK_DEVEL "builds Photobook Dev, a separate app beside the released one")

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS
    Core
    Concurrent
    DBus         # the Trash portal, in a Flatpak
    Gui
    Multimedia
    Network
    Qml
    Quick
    QuickControls2
    Widgets      # QApplication, required by the KDE desktop style for Qt Quick Controls
)

find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS
    Kirigami
    I18n
    CoreAddons
    Config
    KIO          # moving uploaded originals to the trash
)

find_package(Qt6Keychain 0.17 REQUIRED)

# ECM's find module, because exiv2's own CMake package accepts only the exact version asked for.
find_package(LibExiv2 0.28 REQUIRED)

# Imported by the QML files at run time, so CMake cannot see them through linking.
ecm_find_qmlmodule(org.kde.kirigami REQUIRED)
ecm_find_qmlmodule(org.kde.ki18n REQUIRED)
# ConvergentContextMenu for the right-click menus, since 1.7. No version given: ECM checks one only under the
# install prefix, and in the Flatpak the module is in the runtime instead.
ecm_find_qmlmodule(org.kde.kirigamiaddons.components REQUIRED)
ecm_find_qmlmodule(org.kde.kirigamiaddons.formcard REQUIRED)  # the About page; it uses org.kde.coreaddons
ecm_find_qmlmodule(org.kde.coreaddons REQUIRED)
ecm_find_qmlmodule(org.kde.purpose REQUIRED)  # Share
ecm_find_qmlmodule(QtQuick.Dialogs REQUIRED)
ecm_find_qmlmodule(QtMultimedia REQUIRED)

add_subdirectory(src)
add_subdirectory(packaging)

# BUILD_TESTING is ON by default (set by KDECMakeSettings). Turn it off with -DBUILD_TESTING=OFF,
# e.g. for packaging. Run the tests with: ctest --test-dir <build dir>
if(BUILD_TESTING)
    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Test QuickTest Sql)  # Sql: an end-to-end test's database
    add_subdirectory(tests)
endif()

feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)
