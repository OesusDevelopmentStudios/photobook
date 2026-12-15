# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# The app's own update check (its latest release on GitHub, once a day), and the notice of the server's.
add_library(photobook_updates STATIC
    include/ServerUpdateNotice.hpp
    include/UpdateCheck.hpp
    hlp/ReleaseVersion.hpp
    hlp/ReleaseVersion.cpp
    ServerUpdateNotice.cpp
    UpdateCheck.cpp
)

target_include_directories(photobook_updates
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_updates
    PUBLIC
        photobook_settings
        Qt6::Core
    PRIVATE
        Qt6::Network
)

# UpdateCheck and ServerUpdateNotice are exposed to QML (app_manager/QmlForeignTypes.hpp); QML tools read their
# properties from these metatypes.
qt_extract_metatypes(photobook_updates)
