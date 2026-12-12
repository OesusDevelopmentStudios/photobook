# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# Files that integrate the application into the desktop. All are named after the application ID,
# which Flatpak requires for every file it exports to the host; the development app has its own.

if(PHOTOBOOK_DEVEL)
    set(PHOTOBOOK_SUMMARY_SUFFIX " (development build)")
else()
    set(PHOTOBOOK_SUMMARY_SUFFIX "")
endif()

# Start menu entry and "Open with" registration for the listed image types
configure_file(photobook.desktop.in ${PHOTOBOOK_APP_ID}.desktop @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${PHOTOBOOK_APP_ID}.desktop
    DESTINATION ${KDE_INSTALL_APPDIR}
)

# App description for software centres; checked by the appstreamtest test after installation
configure_file(photobook.metainfo.xml.in ${PHOTOBOOK_APP_ID}.metainfo.xml @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${PHOTOBOOK_APP_ID}.metainfo.xml
    DESTINATION ${KDE_INSTALL_METAINFODIR}
)

install(FILES icons/${PHOTOBOOK_APP_ID}.png
    DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps
)
