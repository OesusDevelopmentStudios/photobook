# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# Scrub previews for local videos, made by the app (see include/VideoPreview.hpp). Headers are listed so that AUTOMOC
# finds the Q_OBJECT classes.
add_library(photobook_video_preview STATIC
    include/FrameGrabber.hpp
    include/VideoPreview.hpp
    include/VideoPreviewFactory.hpp
    impl/QtFrameGrabber.hpp
    impl/QtFrameGrabber.cpp
    hlp/PreviewLayout.hpp
    hlp/PreviewLayout.cpp
    FrameGrabber.cpp
    VideoPreview.cpp
    VideoPreviewFactory.cpp
)

# Users of the service see only include/; impl/ and hlp/ stay private to the service.
target_include_directories(photobook_video_preview
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_video_preview
    PUBLIC
        Qt6::Gui  # QImage in the public headers
    PRIVATE
        Qt6::Multimedia  # the second player
)
