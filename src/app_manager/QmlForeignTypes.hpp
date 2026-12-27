/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>

#include "AlbumEditor.hpp"
#include "Albums.hpp"
#include "BulkAlbumEditor.hpp"
#include "BulkEditor.hpp"
#include "BulkTagEditor.hpp"
#include "Connection.hpp"
#include "Downloader.hpp"
#include "ItemTagsEditor.hpp"
#include "Library.hpp"
#include "LibraryTabs.hpp"
#include "LibraryView.hpp"
#include "MediaActions.hpp"
#include "Navigator.hpp"
#include "NewAlbumForm.hpp"
#include "SearchSuggestions.hpp"
#include "SelectableList.hpp"
#include "ServerUpdateNotice.hpp"
#include "SidebarWidth.hpp"
#include "Slideshow.hpp"
#include "TabQueryCheck.hpp"
#include "TagChangesEditor.hpp"
#include "TagEditor.hpp"
#include "TagPaneLayout.hpp"
#include "TagRowsEditor.hpp"
#include "TagSuggestions.hpp"
#include "TileRows.hpp"
#include "UpdateCheck.hpp"
#include "UploadTagEditor.hpp"
#include "Uploader.hpp"
#include "Variants.hpp"
#include "VideoPlayer.hpp"
#include "ViewTransform.hpp"
#include "Viewer.hpp"

// Makes service classes known to QML without the services depending on QML. QML only receives
// these objects from the AppManager; it cannot create them.

namespace photobook::app_manager
{

struct ForeignViewer
{
    Q_GADGET
    QML_FOREIGN(photobook::viewer::Viewer)
    QML_NAMED_ELEMENT(Viewer)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignViewTransform
{
    Q_GADGET
    QML_FOREIGN(photobook::viewer::ViewTransform)
    QML_NAMED_ELEMENT(ViewTransform)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignNavigator
{
    Q_GADGET
    QML_FOREIGN(photobook::viewer::Navigator)
    QML_NAMED_ELEMENT(Navigator)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignVariants
{
    Q_GADGET
    QML_FOREIGN(photobook::library::Variants)
    QML_NAMED_ELEMENT(Variants)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignSlideshow
{
    Q_GADGET
    QML_FOREIGN(photobook::viewer::Slideshow)
    QML_NAMED_ELEMENT(Slideshow)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignVideoPlayer
{
    Q_GADGET
    QML_FOREIGN(photobook::video_player::VideoPlayer)
    QML_NAMED_ELEMENT(VideoPlayer)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignConnection
{
    Q_GADGET
    QML_FOREIGN(photobook::connection::Connection)
    QML_NAMED_ELEMENT(Connection)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignSelectableList
{
    Q_GADGET
    QML_FOREIGN(photobook::library::SelectableList)
    QML_NAMED_ELEMENT(SelectableList)
    QML_UNCREATABLE("A base of the grids' lists")
};

struct ForeignLibrary
{
    Q_GADGET
    QML_FOREIGN(photobook::library::Library)
    QML_NAMED_ELEMENT(Library)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignLibraryView
{
    Q_GADGET
    QML_FOREIGN(photobook::library::LibraryView)
    QML_NAMED_ELEMENT(LibraryView)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignSidebarWidth
{
    Q_GADGET
    QML_FOREIGN(photobook::settings::SidebarWidth)
    QML_NAMED_ELEMENT(SidebarWidth)
    QML_UNCREATABLE("Provided by AppManager")
};

// Not "LibraryTabs": that is the tab bar, LibraryTabs.qml
struct ForeignLibraryTabs
{
    Q_GADGET
    QML_FOREIGN(photobook::library::LibraryTabs)
    QML_NAMED_ELEMENT(LibraryTabList)
    QML_UNCREATABLE("Provided by LibraryView")
};

// Made by each grid that lays out its tiles in rows
struct ForeignTileRows
{
    Q_GADGET
    QML_FOREIGN(photobook::library::TileRows)
    QML_NAMED_ELEMENT(TileRows)
};

struct ForeignTabQueryCheck
{
    Q_GADGET
    QML_FOREIGN(photobook::library::TabQueryCheck)
    QML_NAMED_ELEMENT(TabQueryCheck)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignTagEditor
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::TagEditor)
    QML_NAMED_ELEMENT(TagEditor)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignBulkTagEditor
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::BulkTagEditor)
    QML_NAMED_ELEMENT(BulkTagEditor)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignBulkEditor
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::BulkEditor)
    QML_NAMED_ELEMENT(BulkEditor)
    QML_UNCREATABLE("A base of the bulk editors")
};

struct ForeignBulkAlbumEditor
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::BulkAlbumEditor)
    QML_NAMED_ELEMENT(BulkAlbumEditor)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignUploadTagEditor
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::UploadTagEditor)
    QML_NAMED_ELEMENT(UploadTagEditor)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignMediaActions
{
    Q_GADGET
    QML_FOREIGN(photobook::media_actions::MediaActions)
    QML_NAMED_ELEMENT(MediaActions)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignUploader
{
    Q_GADGET
    QML_FOREIGN(photobook::uploader::Uploader)
    QML_NAMED_ELEMENT(Uploader)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignDownloader
{
    Q_GADGET
    QML_FOREIGN(photobook::downloader::Downloader)
    QML_NAMED_ELEMENT(Downloader)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignServerUpdateNotice
{
    Q_GADGET
    QML_FOREIGN(photobook::updates::ServerUpdateNotice)
    QML_NAMED_ELEMENT(ServerUpdateNotice)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignUpdateCheck
{
    Q_GADGET
    QML_FOREIGN(photobook::updates::UpdateCheck)
    QML_NAMED_ELEMENT(UpdateCheck)
    QML_UNCREATABLE("Provided by AppManager")
};

// The parts the edit views' rows share; QML reads Change from here
struct ForeignTagRowsEditor
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::TagRowsEditor)
    QML_NAMED_ELEMENT(TagRowsEditor)
    QML_UNCREATABLE("A base of the tag editors")
};

struct ForeignTagChangesEditor
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::TagChangesEditor)
    QML_NAMED_ELEMENT(TagChangesEditor)
    QML_UNCREATABLE("A base of the tag editors")
};

struct ForeignItemTagsEditor
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::ItemTagsEditor)
    QML_NAMED_ELEMENT(ItemTagsEditor)
    QML_UNCREATABLE("A base of the tag editors")
};

struct ForeignAlbumEditor
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::AlbumEditor)
    QML_NAMED_ELEMENT(AlbumEditor)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignAlbums
{
    Q_GADGET
    QML_FOREIGN(photobook::library::Albums)
    QML_NAMED_ELEMENT(Albums)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignSearchSuggestions
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::SearchSuggestions)
    QML_NAMED_ELEMENT(SearchSuggestions)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignNewAlbumForm
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::NewAlbumForm)
    QML_NAMED_ELEMENT(NewAlbumForm)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignTagPaneLayout
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::TagPaneLayout)
    QML_NAMED_ELEMENT(TagPaneLayout)
    QML_UNCREATABLE("Provided by AppManager")
};

struct ForeignTagSuggestions
{
    Q_GADGET
    QML_FOREIGN(photobook::tag_editor::TagSuggestions)
    QML_NAMED_ELEMENT(TagSuggestions)
    QML_UNCREATABLE("Provided by TagEditor and SearchSuggestions")
};

}  // namespace photobook::app_manager
