# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# An image file's size, orientation and type, a video's size and recording time, a folder's photos and videos, and
# the desktop's trash; photos and videos dropped from a web page.
add_library(photobook_local_media STATIC
    include/Exiv2Setup.hpp
    include/FolderScanner.hpp
    include/MediaLoader.hpp
    include/Trash.hpp
    include/LocalMediaFactory.hpp
    include/WebMediaFetcher.hpp
    impl/FlatpakTrash.hpp
    impl/FlatpakTrash.cpp
    impl/KioTrash.hpp
    impl/KioTrash.cpp
    impl/PortalTrash.hpp
    impl/PortalTrash.cpp
    impl/QtFolderScanner.hpp
    impl/QtFolderScanner.cpp
    impl/QtMediaLoader.hpp
    impl/QtMediaLoader.cpp
    hlp/FileLocation.hpp
    hlp/FileLocation.cpp
    hlp/ExifCaptureDate.hpp
    hlp/ExifCaptureDate.cpp
    hlp/MediaFiles.hpp
    hlp/MediaFiles.cpp
    hlp/VideoRecordingTime.hpp
    hlp/VideoRecordingTime.cpp
    Exiv2Setup.cpp
    FolderScanner.cpp
    MediaLoader.cpp
    LocalMediaFactory.cpp
    Trash.cpp
    WebMediaFetcher.cpp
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
        Qt6::Gui  # QSize in the public header
    PRIVATE
        photobook_utils
        KF6::I18n
        LibExiv2::LibExiv2
        Qt6::Concurrent
        KF6::KIOCore      # the trash (in a Flatpak, for files on other drives)…
        Qt6::DBus         # …or the Trash portal, in a Flatpak
        KF6::CoreAddons   # KSandbox: are we in a Flatpak?
        Qt6::Network      # photos and videos dropped from a web page
)

# exiv2 reports errors with exceptions, which KDE's compiler settings turn off by default.
kde_target_enable_exceptions(photobook_local_media PRIVATE)
