# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# The server connection and login, the token in the keyring, and the network access QML loads server images with.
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
        photobook_utils
)

qt_extract_metatypes(photobook_connection)
