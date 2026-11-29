# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# What the viewer plays, and the scrub previews the app makes for local videos.
add_library(photobook_video_player STATIC
    include/FrameGrabber.hpp
    include/VideoPlayer.hpp
    include/VideoPlayerFactory.hpp
    include/VideoPreview.hpp
    impl/QtFrameGrabber.hpp
    impl/QtFrameGrabber.cpp
    hlp/PreviewLayout.hpp
    hlp/PreviewLayout.cpp
    FrameGrabber.cpp
    VideoPlayer.cpp
    VideoPlayerFactory.cpp
    VideoPreview.cpp
)

target_include_directories(photobook_video_player
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_video_player
    PUBLIC
        photobook_connection
        photobook_settings
        Qt6::Core
        Qt6::Gui  # QImage in the public headers
    PRIVATE
        Qt6::Multimedia
        photobook_utils
        KF6::I18n
)

qt_extract_metatypes(photobook_video_player)
