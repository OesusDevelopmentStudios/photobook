# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

include(ECMAddTests)

# Shared fakes for the tests, e.g. #include "fakes/FakeServer.hpp"
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

ecm_add_test(utils/TestAppIdentity.cpp
    LINK_LIBRARIES photobook_utils Qt6::Test KF6::CoreAddons KF6::I18n
)
target_compile_definitions(TestAppIdentity PRIVATE
    EXPECTED_VERSION="${PROJECT_VERSION}"
    EXPECTED_APP_ID="${PHOTOBOOK_APP_ID}"
    EXPECTED_COMPONENT_NAME="${PHOTOBOOK_EXECUTABLE}"
    EXPECTED_DISPLAY_NAME="${PHOTOBOOK_DISPLAY_NAME}"
)

ecm_add_tests(
    utils/TestCommandLine.cpp
    utils/TestDuration.cpp
    utils/TestFileHash.cpp
    utils/TestFreeFilePath.cpp
    utils/TestMachineId.cpp
    LINK_LIBRARIES photobook_utils Qt6::Test
)

ecm_add_test(utils/TestJobResult.cpp
    LINK_LIBRARIES photobook_utils Qt6::Test KF6::CoreAddons
)

ecm_add_test(services/local_media/TestMediaLoader.cpp
    LINK_LIBRARIES photobook_local_media Qt6::Test KF6::I18n LibExiv2::LibExiv2
)
kde_target_enable_exceptions(TestMediaLoader PRIVATE)  # exiv2 writes the test EXIF data

ecm_add_test(services/local_media/TestFolderScanner.cpp
    LINK_LIBRARIES photobook_local_media Qt6::Test
)

ecm_add_test(services/local_media/TestFlatpakTrash.cpp
    LINK_LIBRARIES photobook_local_media Qt6::Test KF6::I18n
)
# Tests the trash in impl/, which the factory picks only in a Flatpak
target_include_directories(TestFlatpakTrash PRIVATE ${PROJECT_SOURCE_DIR}/src/services/local_media)

# A web server of its own on this computer
ecm_add_test(services/local_media/TestWebMediaFetcher.cpp
    LINK_LIBRARIES photobook_local_media Qt6::Network Qt6::Test KF6::I18n
)

ecm_add_tests(
    services/viewer/TestViewer.cpp
    services/viewer/TestViewTransform.cpp
    services/viewer/TestNavigator.cpp
    services/viewer/TestLibraryNavigation.cpp
    services/viewer/TestSlideshow.cpp
    LINK_LIBRARIES photobook_viewer Qt6::Network Qt6::Test KF6::I18n
)

ecm_add_test(services/viewer/TestCameraText.cpp
    LINK_LIBRARIES photobook_viewer Qt6::Test
)
# Tests the rules in hlp/.
target_include_directories(TestCameraText PRIVATE ${PROJECT_SOURCE_DIR}/src/services/viewer)

ecm_add_tests(
    services/video_player/TestVideoPlayer.cpp
    services/video_player/TestPreviewLayout.cpp
    services/video_player/TestVideoPreview.cpp
    services/video_player/TestVideoPreviewFrames.cpp
    LINK_LIBRARIES photobook_video_player Qt6::Test
)
# Tests the layout in hlp/, which is the server's
target_include_directories(TestPreviewLayout PRIVATE ${PROJECT_SOURCE_DIR}/src/services/video_player)

ecm_add_tests(
    services/settings/TestSettings.cpp
    services/settings/TestSidebarWidth.cpp
    LINK_LIBRARIES photobook_settings Qt6::Test
)

ecm_add_test(services/server_client/TestServerClient.cpp
    LINK_LIBRARIES photobook_server_client Qt6::Network Qt6::Test
)

ecm_add_tests(
    services/connection/TestConnection.cpp
    services/connection/TestNetworkAccess.cpp
    services/connection/TestTokenStore.cpp
    LINK_LIBRARIES photobook_connection Qt6Keychain::Qt6Keychain Qt6::Test
)
# Tests the error mapping in hlp/; the keyring itself is not used in tests.
target_include_directories(TestTokenStore PRIVATE ${PROJECT_SOURCE_DIR}/src/services/connection)

ecm_add_tests(
    services/library/TestLibrary.cpp
    services/library/TestAlbums.cpp
    services/library/TestLibraryView.cpp
    services/library/TestLibraryTabs.cpp
    services/library/TestTabQueryCheck.cpp
    services/library/TestTabContent.cpp
    services/library/TestVariants.cpp
    LINK_LIBRARIES photobook_library Qt6::Test KF6::I18n
)

# Its sources are QStandardItemModels.
ecm_add_test(services/library/TestTileRows.cpp
    LINK_LIBRARIES photobook_library Qt6::Gui Qt6::Test
)

ecm_add_tests(
    services/tag_editor/TestTagRules.cpp
    services/tag_editor/TestNamespaces.cpp
    services/tag_editor/TestTagSuggestions.cpp
    services/tag_editor/TestTagPaneLayout.cpp
    services/tag_editor/TestTagEditor.cpp
    services/tag_editor/TestAlbumEditor.cpp
    services/tag_editor/TestNewAlbumForm.cpp
    services/tag_editor/TestBulkTagEditor.cpp
    services/tag_editor/TestBulkAlbumEditor.cpp
    services/tag_editor/TestUploadTagEditor.cpp
    LINK_LIBRARIES photobook_tag_editor Qt6::Test KF6::I18n
)
# Tests the rules in hlp/.
target_include_directories(TestTagRules PRIVATE ${PROJECT_SOURCE_DIR}/src/services/tag_editor)

ecm_add_test(services/uploader/TestUploader.cpp
    LINK_LIBRARIES photobook_uploader Qt6::Network Qt6::Test KF6::I18n
)

ecm_add_test(services/downloader/TestDownloader.cpp
    LINK_LIBRARIES photobook_downloader Qt6::Test KF6::I18n
)

ecm_add_test(services/updates/TestUpdateCheck.cpp
    LINK_LIBRARIES photobook_updates Qt6::Network Qt6::Test
)
# Also tests the version comparison in hlp/.
target_include_directories(TestUpdateCheck PRIVATE ${PROJECT_SOURCE_DIR}/src/services/updates)

ecm_add_test(services/updates/TestServerUpdateNotice.cpp
    LINK_LIBRARIES photobook_updates Qt6::Test
)

ecm_add_test(services/media_actions/TestMediaActions.cpp
    LINK_LIBRARIES photobook_media_actions Qt6::Gui Qt6::Test KF6::I18n LibExiv2::LibExiv2
)
# hlp/PngChunks.hpp, to make the test files
target_include_directories(TestMediaActions PRIVATE ${PROJECT_SOURCE_DIR}/src/services/media_actions)
kde_target_enable_exceptions(TestMediaActions PRIVATE)  # exiv2, to give the test files an orientation
# The clipboard needs a GUI platform; offscreen keeps it in the process.
set_tests_properties(TestMediaActions PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

ecm_add_test(packaging/TestDesktopFile.cpp
    LINK_LIBRARIES photobook_local_media Qt6::Gui Qt6::Test KF6::I18n
)
target_compile_definitions(TestDesktopFile PRIVATE
    DESKTOP_FILE="${PROJECT_BINARY_DIR}/packaging/${PHOTOBOOK_APP_ID}.desktop"
)

ecm_add_test(packaging/TestFlatpakManifests.cpp
    LINK_LIBRARIES Qt6::Core Qt6::Test
)
target_compile_definitions(TestFlatpakManifests PRIVATE
    FLATPAK_DIR="${PROJECT_SOURCE_DIR}/packaging/flatpak"
)

# Against a real photobook-db server, which e2e/run_end_to_end_tests.py starts; they skip themselves without it.
ecm_add_tests(
    e2e/TestEndToEndLogin.cpp
    e2e/TestEndToEndLibrary.cpp
    e2e/TestEndToEndDuplicates.cpp
    e2e/TestEndToEndLibraryTabs.cpp
    e2e/TestEndToEndAlbums.cpp
    e2e/TestEndToEndRestrictions.cpp
    e2e/TestEndToEndLocalLibrary.cpp
    e2e/TestEndToEndVideos.cpp
    e2e/TestEndToEndRotation.cpp
    e2e/TestEndToEndDelete.cpp
    e2e/TestEndToEndOwners.cpp
    e2e/TestEndToEndVariants.cpp
    LINK_LIBRARIES photobook_uploader photobook_downloader photobook_library photobook_tag_editor
        photobook_media_actions photobook_connection photobook_local_media photobook_utils Qt6::Gui Qt6::Network Qt6::Test
        KF6::I18n
)

# It makes tags automatic in the server's database, as the test server has no tagger.
ecm_add_test(e2e/TestEndToEndAutomaticTags.cpp
    LINK_LIBRARIES photobook_uploader photobook_library photobook_tag_editor photobook_connection photobook_local_media
        photobook_utils Qt6::Gui Qt6::Network Qt6::Sql Qt6::Test KF6::I18n
)

# The app's own window, offscreen like the QML tests
ecm_add_test(e2e/TestEndToEndWindow.cpp
    LINK_LIBRARIES photobook_ui photobook_uiplugin Qt6::QuickControls2 Qt6::Widgets Qt6::Test KF6::I18n KF6::I18nQml
)
set_tests_properties(TestEndToEndWindow PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_FORCE_STDERR_LOGGING=1")

# The QML tests, tst_*.qml in qml/: one Qt Quick Test executable that uses the application's QML module,
# offscreen. Qt's messages go to stderr, not to the system journal, so failures show in the test output.
add_executable(TestQml qml/TestQml.cpp qml/FakeTagRowsEditor.hpp qml/TestServices.hpp)
target_link_libraries(TestQml PRIVATE
    photobook_ui
    photobook_uiplugin
    Qt6::QuickTest
    Qt6::QuickControls2
    Qt6::Widgets
    KF6::I18n
    KF6::I18nQml
)
target_compile_definitions(TestQml PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
add_test(NAME TestQml COMMAND TestQml)
set_tests_properties(TestQml PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_FORCE_STDERR_LOGGING=1")
