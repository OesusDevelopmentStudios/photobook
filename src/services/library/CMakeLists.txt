# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# A search's media for the library grid, the albums for the album tabs, the rows of their grids, an item's variants, and
# the library page's layout and tabs, kept between runs.
add_library(photobook_library STATIC
    hlp/SearchText.hpp
    include/Albums.hpp
    include/Library.hpp
    include/LibraryTabs.hpp
    include/LibraryView.hpp
    include/SelectableList.hpp
    include/TabContent.hpp
    include/TabQueryCheck.hpp
    include/TileRows.hpp
    include/Variants.hpp
    Albums.cpp
    Library.cpp
    LibraryTabs.cpp
    LibraryView.cpp
    SelectableList.cpp
    TabContent.cpp
    TabQueryCheck.cpp
    TileRows.cpp
    Variants.cpp
)

target_include_directories(photobook_library
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_library
    PUBLIC
        Qt6::Core
        photobook_connection
        photobook_settings
        photobook_utils
    PRIVATE
        KF6::I18n
)

qt_extract_metatypes(photobook_library)
