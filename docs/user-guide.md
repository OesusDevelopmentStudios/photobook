# User guide

Photobook works in two ways. [On its own](#the-viewer) it shows photos and videos from your folders. Connected to a
photobook-db server it is also a [library](#the-library), in which you find photos and videos by their tags.

Most buttons show an icon only: point at one to see what it does.

## The viewer

Open a photo or video from the file manager, with **Open File…** or **Open Folder…**, or drop it on the window. The
arrows beside the position (e.g. "3 of 24") step through the folder, or through the search the photo was opened from.

| To | Do this |
|---|---|
| go to the previous or next one | Left, Right |
| zoom | mouse wheel, pinch, or Ctrl++ and Ctrl+− |
| change between the whole photo and its actual size | double-click; F for the whole photo, Ctrl+0 for the actual size |
| rotate a photo | Ctrl+L, Ctrl+R; then Ctrl+S to save the rotation in the file |
| copy it | Ctrl+C |
| start a slideshow | F5; Space pauses, Escape ends it |
| play or pause a video | Space |
| jump 5 seconds in a video | Shift+Left, Shift+Right |
| show a video in full screen | F11 |
| move a file to the trash | Delete |

**Share** has Copy and the ways KDE offers to send the file, e.g. by mail or to a phone with KDE Connect. A
right-click has more, such as **Open Containing Folder**. The line at the bottom opens for the details: when it was
taken, the camera, the program that made it, and where the file is.

Photobook reads JPEG, PNG, GIF, WebP, BMP, TIFF, AVIF, HEIF and JPEG XL images, and MP4, MOV, WebM, MKV and AVI videos.

## Connecting to a server

- **On this computer:** choose **Use a Local Server…** on the Welcome page. It shows the command that installs the
  server and leads you through the rest.
- **On another computer:** choose **Use a Remote Server…**, enter the address you were given, e.g.
  `raspberrypi.local:8737`, press **Check**, and log in.

You stay logged in until you log out in **Settings → Account**. The server's admin decides what you may see, and whether
you may delete. What you may not see does not show anywhere.

## The library

A click on a tile opens it in the viewer. The tiles become larger and smaller with the slider in the sidebar or with
Ctrl and the mouse wheel. F9 shows and hides the sidebar, and dragging its edge makes it wider; a double-click on the
edge gives it its first width back.

**Sort** and **Group** are in the sidebar. Photos and videos can be grouped by year or month, albums by category, or by
year when they are sorted by date.

### Tabs

The library begins with two tabs, **Library** for photos and videos and **Albums**. Add more in **Settings → Library**:
a tab can have a **filter**, a search that always applies in it, e.g. `category:photo` for a tab of your photos only.
Drag the tabs to change their order.

Each tab keeps its own sorting and grouping. It also keeps its own search until the app is closed.

### Searching

Type tags into the search field (Ctrl+F) and press Enter. While you type, tags that match are suggested: the arrow keys
pick one, Tab or Enter takes it. F1 shows these rules in the app.

| Search | Finds |
|---|---|
| `beach` | everything tagged beach |
| `beach sunset` | what has both tags |
| `beach -rating:private` | beach, but nothing private |
| `beach\|lake` | beach, lake, or both |
| `author:sample_artist` | everything made by sample_artist |
| `character:(hero\|villain)` | either character |
| `summer_*` | every tag that starts with summer_ |
| `-album:*` | what is in no album |
| `year:2025` | taken in 2025; `meta:2025` finds the same |
| `month:2025-06..2025-08` | taken from June to August 2025 |
| `date:2025-07-14` | taken on that day |
| `character:hero@sample_studio` | only sample_studio's hero (see [Tags](#tags)) |
| `(beach,sunset)\|lake` | beach and sunset together, or lake |

A space starts the next tag, so names have `_` in place of spaces, and groups in brackets have no spaces.

In an albums tab the same rules search the albums' own tags. There, a plain word also finds a part of an album's name.

## Tags

A tag has a kind and a name, e.g. `author:sample_artist`. A tag without a kind is a general one. In the viewer, **Show
Tags** in the line at the bottom opens a pane with the photo's tags. A click on a tag searches for it; a click on an
album's tag opens the album.

**Edit Tags** opens the fields for changes, and **Save** keeps them. What you change, everybody who uses the library
sees.

- **Rating** says who may see the photo or video. Everything has one; it can be changed, but not removed.
- **Category** is one of the values the admin set, e.g. photo or artwork.
- **Owners:** two tags may have the same name and mean different things. Type `hero@sample_studio` for the hero of
  sample_studio; it is shown as "hero (sample studio)". The photo also gets the tag `copyright:sample_studio`.
- Some tags bring others: if the admin set that `house` implies `building`, a photo tagged house also gets building.
- **Automatic tags:** a server with auto tagging adds tags by itself, marked with a wand. **Keep This Automatic Tag**
  makes one your own. If you remove one, the server does not add it to that photo again.

The server's [tags guide](https://github.com/OesusDevelopmentStudios/photobook-db/blob/master/docs/tags.md) explains
tags in full.

### Many at once

Select with Ctrl+click, or Shift+click for a whole range; or press **Edit Tags** in the sidebar, after which every
click selects. The sidebar then shows the tags that all selected ones share. Change them and press **Apply**. Escape
ends selecting. Up to 1,000 can be changed at once.

Albums are selected and changed in the same way: their category, rating and tags.

## Albums

A click on an album opens it, with its photos and videos in the album's own order. Alt+click opens it in the viewer at
once.

- **Make an album:** while editing tags, press the **+** beside the album field. Give it a name and, if you like, a
  category. The album is made when you save, with the photos you are editing.
- **Add to an album:** type the album's tag into the album field.
- **Edit** in an open album changes its name, tag, rating and tags. In this mode you also drag photos into another
  order. The new order applies at once and for everybody; the rest is saved with **Save**. A drop on the bar at the
  bottom, or Escape, puts dragged photos back.
- **Remove from Album** takes the selected ones out. They stay in the library.

An album has the strictest rating of what is in it, unless it is given another one. It is hidden from everybody who may
not see that rating. A more open rating shows the album, but never a photo above what a person may see.

## Variants

Photos that belong together, such as a picture with and without text, can be linked as variants. The library then shows
one tile for all of them.

- **Link:** select them, right-click and choose **Link as Variants**. The first one in the grid is the one shown.
- **See them:** in the viewer, **Variants** opens a strip with all of them; a click shows one.
- **Choose which one the library shows:** press the star on it in the strip. This applies to everybody.
- **Unlink:** press the minus on it.

Each variant has its own tags. Deleting or tagging changes only the one shown.

## Uploading

Drop files or a folder on the left half of the window, choose **Upload…** in the library's menu, or **Import to Server**
while you view a file of your own. Add the tags that all of the files should have, and press **Start Upload**. You can
go on using the app meanwhile.

- A file the server already has is not uploaded twice.
- **Move the originals to the trash** does so for each file once the server has it.
- **Link the files as variants of each other** does that once they are uploaded.
- A file without a rating gets the most open one.

## Downloading and deleting

- **Photos** can be copied with a right-click in the library, and copied or shared in the viewer.
- **Videos** on another computer are saved with **Download…** first. If the server runs on your computer, they are
  copied and shared as photos are.
- **Delete…** is there if the admin allows it for your account. What you delete disappears for everybody; the admin can
  bring it back for some days.
