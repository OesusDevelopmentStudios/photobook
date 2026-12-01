# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# Library files into a folder on this computer.
add_library(photobook_downloader STATIC
    include/Downloader.hpp
    Downloader.cpp
)

target_include_directories(photobook_downloader
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_downloader
    PUBLIC
        photobook_connection
        photobook_settings
        Qt6::Core
    PRIVATE
        KF6::I18n
)

# Downloader is exposed to QML (app_manager/QmlForeignTypes.hpp); QML tools read its properties from these metatypes.
qt_extract_metatypes(photobook_downloader)
