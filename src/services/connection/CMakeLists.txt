# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# The connection to a photobook-db server and the login (see include/Connection.hpp), the token in the keyring
# (include/TokenStore.hpp) and the network access QML loads server images with (include/NetworkAccess.hpp).
add_library(photobook_connection STATIC
    include/Connection.hpp
    include/ConnectionFactory.hpp
    include/NetworkAccess.hpp
    include/TokenStore.hpp
    impl/AuthorizingNetworkAccessManager.hpp
    impl/AuthorizingNetworkAccessManager.cpp
    impl/KeychainTokenStore.hpp
    impl/KeychainTokenStore.cpp
    hlp/KeychainErrors.hpp
    hlp/KeychainErrors.cpp
    hlp/ServerAddress.hpp
    hlp/ServerAddress.cpp
    Connection.cpp
    ConnectionFactory.cpp
    NetworkAccess.cpp
    TokenStore.cpp
)

# Users of the service see only include/; hlp/ stays private to the service.
target_include_directories(photobook_connection
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_connection
    PUBLIC
        Qt6::Core
        Qt6::Network
        Qt6::Qml
        photobook_server_client
        photobook_settings
    PRIVATE
        KF6::I18n
        Qt6Keychain::Qt6Keychain
        photobook_utils  # this computer's machine ID
)

# Connection is exposed to QML (app_manager/QmlForeignTypes.hpp); QML tools read its properties from these metatypes.
qt_extract_metatypes(photobook_connection)
