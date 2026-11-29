# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# Reads size, orientation and type of an image file, and tells video files (see include/ImageLoader.hpp).
add_library(photobook_image_loader STATIC
    include/ImageLoader.hpp
    include/ImageLoaderFactory.hpp
    impl/QtImageLoader.hpp
    ImageLoader.cpp
    ImageLoaderFactory.cpp
    impl/QtImageLoader.cpp
    hlp/ExifCaptureDate.hpp
    hlp/ExifCaptureDate.cpp
    hlp/VideoRecordingTime.hpp
    hlp/VideoRecordingTime.cpp
)

# Users of the service see only include/; impl/ stays private to the service.
target_include_directories(photobook_image_loader
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_image_loader
    PUBLIC
        Qt6::Gui        # QImageIOHandler, QSize in the public header
    PRIVATE
        KF6::I18n
        LibExiv2::LibExiv2
)

# exiv2 reports errors with exceptions, which KDE's compiler settings turn off by default.
kde_target_enable_exceptions(photobook_image_loader PRIVATE)
