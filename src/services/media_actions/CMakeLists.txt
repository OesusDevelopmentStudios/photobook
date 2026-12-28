# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

add_library(photobook_media_actions STATIC
    include/MediaActions.hpp
    include/MediaActionsFactory.hpp
    include/FileManager.hpp
    impl/KioFileManager.hpp
    impl/KioFileManager.cpp
    hlp/FileRotation.hpp
    hlp/FileRotation.cpp
    hlp/PngChunks.hpp
    hlp/PngChunks.cpp
    MediaActions.cpp
    MediaActionsFactory.cpp
)

target_include_directories(photobook_media_actions
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_media_actions
    PUBLIC
        photobook_connection
        photobook_local_media  # the Trash in the public header
        Qt6::Core
    PRIVATE
        photobook_utils
        Qt6::Gui
        KF6::I18n
        KF6::KIOGui
        LibExiv2::LibExiv2
)

# exiv2 reports errors with exceptions, which KDE's compiler settings turn off by default.
kde_target_enable_exceptions(photobook_media_actions PRIVATE)

qt_extract_metatypes(photobook_media_actions)
