# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# Photos and videos on this computer: an image file's size, orientation and type, a video's size and recording time
# (see include/MediaLoader.hpp), and the photos and videos in a folder (see include/FolderScanner.hpp).
add_library(photobook_local_media STATIC
    include/FolderScanner.hpp
    include/MediaLoader.hpp
    include/LocalMediaFactory.hpp
    impl/QtFolderScanner.hpp
    impl/QtFolderScanner.cpp
    impl/QtMediaLoader.hpp
    impl/QtMediaLoader.cpp
    hlp/ExifCaptureDate.hpp
    hlp/ExifCaptureDate.cpp
    hlp/MediaFiles.hpp
    hlp/MediaFiles.cpp
    hlp/VideoRecordingTime.hpp
    hlp/VideoRecordingTime.cpp
    FolderScanner.cpp
    MediaLoader.cpp
    LocalMediaFactory.cpp
)

target_include_directories(photobook_local_media
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_local_media
    PUBLIC
        Qt6::Core
        Qt6::Gui  # QImageIOHandler, QSize in the public header
    PRIVATE
        KF6::I18n
        LibExiv2::LibExiv2
        Qt6::Concurrent  # reads capture dates in parallel
)

# exiv2 reports errors with exceptions, which KDE's compiler settings turn off by default.
kde_target_enable_exceptions(photobook_local_media PRIVATE)
