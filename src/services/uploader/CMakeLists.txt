# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

add_library(photobook_uploader STATIC
    include/Uploader.hpp
    include/UploaderFactory.hpp
    Uploader.cpp
    UploaderFactory.cpp
)

target_include_directories(photobook_uploader
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_uploader
    PUBLIC
        photobook_connection
        photobook_local_media  # the Trash in the public header
        photobook_tag_editor
        Qt6::Core
    PRIVATE
        photobook_utils
        Qt6::Concurrent
        KF6::I18n
)

# Uploader is exposed to QML (app_manager/QmlForeignTypes.hpp); QML tools read its properties from these metatypes.
qt_extract_metatypes(photobook_uploader)
