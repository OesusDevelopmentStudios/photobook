# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# Lists the images and videos in a folder (see include/FolderScanner.hpp).
add_library(photobook_folder_scanner STATIC
    include/FolderScanner.hpp
    include/FolderScannerFactory.hpp
    impl/QtFolderScanner.hpp
    impl/QtFolderScanner.cpp
    hlp/ImageFiles.hpp
    hlp/ImageFiles.cpp
    FolderScanner.cpp
    FolderScannerFactory.cpp
)

# Users of the service see only include/; impl/ and hlp/ stay private to the service.
target_include_directories(photobook_folder_scanner
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_folder_scanner
    PUBLIC
        photobook_image_loader
        Qt6::Core
    PRIVATE
        Qt6::Gui
        Qt6::Concurrent  # reads capture dates in parallel
)
