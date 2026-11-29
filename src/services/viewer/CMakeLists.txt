# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# The viewer page's state: the open file (include/Viewer.hpp), how it is turned and zoomed (ViewTransform.hpp),
# stepping through its folder or the library's search (Navigator.hpp) and the slideshow (Slideshow.hpp). Headers are
# listed so that AUTOMOC finds the Q_OBJECT classes.
add_library(photobook_viewer STATIC
    include/Navigator.hpp
    include/Slideshow.hpp
    include/Viewer.hpp
    include/ViewTransform.hpp
    Navigator.cpp
    Slideshow.cpp
    Viewer.cpp
    ViewTransform.cpp
)

target_include_directories(photobook_viewer PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(photobook_viewer
    PUBLIC
        photobook_library
        photobook_local_media
        photobook_settings
        Qt6::Core
    PRIVATE
        Qt6::Concurrent  # lists the folder in the background
)

# Its classes are exposed to QML (app_manager/QmlForeignTypes.hpp); QML tools read their properties from these metatypes.
qt_extract_metatypes(photobook_viewer)
