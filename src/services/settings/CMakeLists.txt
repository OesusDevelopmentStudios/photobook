# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# Settings kept between runs (see include/Settings.hpp).
add_library(photobook_settings STATIC
    include/Settings.hpp
    include/SettingsFactory.hpp
    Settings.cpp
    SettingsFactory.cpp
)

target_include_directories(photobook_settings
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(photobook_settings
    PUBLIC
        Qt6::Core
        KF6::ConfigCore
)
