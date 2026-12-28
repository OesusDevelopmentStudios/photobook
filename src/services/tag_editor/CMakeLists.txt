# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios

# hlp/ holds the rules a change is checked against before it is sent.
add_library(photobook_tag_editor STATIC
    include/AlbumEditor.hpp
    include/BulkAlbumEditor.hpp
    include/BulkEditor.hpp
    include/BulkTagEditor.hpp
    include/ItemTagsEditor.hpp
    include/Namespaces.hpp
    include/NewAlbumForm.hpp
    include/SearchSuggestions.hpp
    include/TagChangesEditor.hpp
    include/TagEditor.hpp
    include/TagRowsEditor.hpp
    include/TagSuggestions.hpp
    include/TagPaneLayout.hpp
    include/UploadTagEditor.hpp
    hlp/TagNames.hpp
    hlp/TagNames.cpp
    hlp/SearchOperand.hpp
    hlp/SearchOperand.cpp
    impl/NamespaceRows.hpp
    impl/NamespaceRows.cpp
    AlbumEditor.cpp
    BulkAlbumEditor.cpp
    BulkEditor.cpp
    BulkTagEditor.cpp
    ItemTagsEditor.cpp
    Namespaces.cpp
    NewAlbumForm.cpp
    SearchSuggestions.cpp
    TagChangesEditor.cpp
    TagEditor.cpp
    TagRowsEditor.cpp
    TagSuggestions.cpp
    TagPaneLayout.cpp
    UploadTagEditor.cpp
)

target_include_directories(photobook_tag_editor
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(photobook_tag_editor
    PUBLIC
        photobook_connection
        Qt6::Core
    PRIVATE
        KF6::I18n
)

qt_extract_metatypes(photobook_tag_editor)
