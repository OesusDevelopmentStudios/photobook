# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# Static, so that tests can link the same code as the application.
add_library(photobook_utils STATIC
    utils/AppIdentity.cpp
    utils/CommandLine.cpp
    utils/Duration.cpp
    utils/FileHash.cpp
    utils/FreeFilePath.cpp
    utils/JobResult.cpp
    utils/MachineId.cpp
)

# Lets every target that links photobook_utils write #include "utils/AppIdentity.hpp".
target_include_directories(photobook_utils PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_definitions(photobook_utils PRIVATE
    PHOTOBOOK_VERSION="${PROJECT_VERSION}"
    PHOTOBOOK_APP_ID="${PHOTOBOOK_APP_ID}"
    PHOTOBOOK_COMPONENT_NAME="${PHOTOBOOK_EXECUTABLE}"
    PHOTOBOOK_DEVEL=$<BOOL:${PHOTOBOOK_DEVEL}>
)

target_link_libraries(photobook_utils
    PUBLIC
        Qt6::Core
    PRIVATE
        KF6::CoreAddons
        KF6::I18n
)

# Services whose types QML uses (app_manager/QmlForeignTypes.hpp) extract metatypes for the QML tools.
add_subdirectory(services/local_media)
add_subdirectory(services/viewer)
add_subdirectory(services/settings)
add_subdirectory(services/server_client)
add_subdirectory(services/connection)
add_subdirectory(services/library)
add_subdirectory(services/tag_editor)
add_subdirectory(services/uploader)
add_subdirectory(services/downloader)
add_subdirectory(services/media_actions)
add_subdirectory(services/video_player)
add_subdirectory(services/updates)

# Also a QML module, so the application and the QML tests use the same one. Its URI is the release app ID, also in
# a development build; main.cpp loads Main.qml from it with loadFromModule().
qt_add_library(photobook_ui STATIC)

# QML modules go into folders named after their URI under one root, where qmllint and the QML tests find them.
set(QT_QML_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml)

set(qmlFiles
    qml/AlbumOverviewPage.qml
    qml/AlbumsSidebar.qml
    qml/AlbumsView.qml
    qml/AlbumTagField.qml
    qml/AlbumTile.qml
    qml/AutomaticMark.qml
    qml/BulkTagPanel.qml
    qml/ChoiceList.qml
    qml/ConnectPage.qml
    qml/DeleteDialog.qml
    qml/DownloadIndicator.qml
    qml/DropOverlay.qml
    qml/EdgeFade.qml
    qml/EditTagsButton.qml
    qml/FieldFrame.qml
    qml/FloatingControls.qml
    qml/GroupHeading.qml
    qml/IconButton.qml
    qml/LibraryPage.qml
    qml/LibrarySearchField.qml
    qml/LibrarySidebar.qml
    qml/LibraryTabs.qml
    qml/LibraryTabsSettings.qml
    qml/LibraryTile.qml
    qml/LocalServerPage.qml
    qml/Main.qml
    qml/MediaDetailsFooter.qml
    qml/MediaDetailsZone.qml
    qml/MediaTileMenu.qml
    qml/NewAlbumDialog.qml
    qml/PageStacks.js
    qml/PlainText.js
    qml/SearchBar.qml
    qml/SearchHelpSheet.qml
    qml/SelectionMark.qml
    qml/ServerUpdateBanner.qml
    qml/SettingsField.qml
    qml/SettingsPage.qml
    qml/SettingsSection.qml
    qml/SettingsSidebar.qml
    qml/ShareAction.qml
    qml/ShareDialog.qml
    qml/SidebarEdge.qml
    qml/SlideshowControls.qml
    qml/SlideshowVideo.qml
    qml/TagChip.qml
    qml/TagNameField.qml
    qml/TagPane.qml
    qml/TagRow.qml
    qml/TagSuggestionContent.qml
    qml/TagValueBox.qml
    qml/ThumbnailBadge.qml
    qml/ThumbnailButton.qml
    qml/TileGrid.qml
    qml/TileRowsView.qml
    qml/TileSizeSlider.qml
    qml/TileSizeWheel.qml
    qml/ToolbarPriority.qml
    qml/TransferIndicator.qml
    qml/TransferQuitPrompts.qml
    qml/UnsavedChangesDialog.qml
    qml/UpdateBanner.qml
    qml/UploadPage.qml
    qml/VariantsButton.qml
    qml/VideoControls.qml
    qml/ViewerPage.qml
    qml/WelcomePage.qml
)

# At the module's root, though they are in qml/ here: only files at the root see the module's C++ types.
foreach(qmlFile ${qmlFiles})
    get_filename_component(fileName ${qmlFile} NAME)
    set_source_files_properties(${qmlFile} PROPERTIES QT_RESOURCE_ALIAS ${fileName})
endforeach()

qt_add_qml_module(photobook_ui
    URI io.github.oesusdevelopmentstudios.photobook
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml  # where the QML engine looks for modules in the resources
    SOURCES
        app_manager/AppManager.hpp
        app_manager/AppManager.cpp
        app_manager/QmlForeignTypes.hpp
        app_manager/VideoPreviewImageProvider.hpp
        app_manager/VideoPreviewImageProvider.cpp
    QML_FILES ${qmlFiles}
)

# Qt gives the module's generated targets (resources, plugin) the folders of generated headers, and they can be
# built before those exist; with warnings as errors, a missing include folder would stop the build.
foreach(generatingTarget photobook_ui photobook_uiplugin)
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${generatingTarget}_autogen/include)
endforeach()

# Qt's generated QML type registration includes the headers by file name only.
target_include_directories(photobook_ui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/app_manager
)

target_link_libraries(photobook_ui PUBLIC
    photobook_utils
    photobook_settings
    photobook_viewer
    photobook_connection
    photobook_library
    photobook_tag_editor
    photobook_uploader
    photobook_downloader
    photobook_updates
    photobook_media_actions
    photobook_video_player
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

add_executable(photobook main.cpp)
set_target_properties(photobook PROPERTIES OUTPUT_NAME ${PHOTOBOOK_EXECUTABLE})

target_link_libraries(photobook PRIVATE
    photobook_ui
    photobook_uiplugin  # the QML module's types, imported in main.cpp
    Qt6::Widgets
    KF6::CoreAddons
    KF6::I18n
    KF6::I18nQml
)

install(TARGETS photobook ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
