# Photobook

[![CI](https://github.com/OesusDevelopmentStudios/photobook/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/OesusDevelopmentStudios/photobook/actions/workflows/ci.yml)
[![Latest release](https://img.shields.io/github/v/tag/OesusDevelopmentStudios/photobook?sort=semver&label=release)](https://github.com/OesusDevelopmentStudios/photobook/releases)
[![C++23](https://img.shields.io/badge/C%2B%2B-23-blue?logo=cplusplus)](CMakeLists.txt)
[![Qt](https://img.shields.io/badge/Qt-6.8-41CD52?logo=qt)](CMakeLists.txt)
[![KDE Frameworks](https://img.shields.io/badge/KDE_Frameworks-6.21-1D99F3?logo=kde)](CMakeLists.txt)

Manage your photos and videos in an organised way.

Photobook is a photo and video viewer and library for KDE Plasma.

- **On its own** it is a simple viewer: open a photo or video from Dolphin or by dropping it on the window, zoom,
  rotate, play, step through the folder, run a slideshow, copy or share a file or move it to the trash.
- **Connected to a [photobook-db](https://github.com/OesusDevelopmentStudios/photobook-db) server** it becomes a
  library built on tags: search by tags and dates, keep searches as tabs, group by year or month, edit the tags of many
  photos at once, put albums in your own order, link variants of a picture, and upload by dropping files on the window.
- **With a server that tags by itself**, the
  [auto-tagging edition](https://github.com/OesusDevelopmentStudios/photobook-db/blob/master/docs/auto-tagging.md), the
  tags it added are marked: keep them as your own, or remove them and it never adds them to that photo or video again.

How to use all this is in the [user guide](docs/user-guide.md).

To set up a server, see [photobook-db's install guide](https://github.com/OesusDevelopmentStudios/photobook-db#install).
Photobook and photobook-db go together by their 0.x line: Photobook 0.4 needs photobook-db 0.4. From an older version,
[update the server first](https://github.com/OesusDevelopmentStudios/photobook-db/blob/master/docs/updating-to-0.4.md).

## Install

Download `photobook-0.4.0.flatpak` from the [latest release](https://github.com/OesusDevelopmentStudios/photobook/releases/latest)
and install it for your user. The KDE runtime it needs comes from Flathub:

    flatpak install --user photobook-0.4.0.flatpak

Most phone videos are H.264 or HEVC, which the Flatpak plays with the runtime's codecs extension. If Flatpak
did not install it along with the app, install it once:

    flatpak install --user flathub org.freedesktop.Platform.codecs-extra//25.08-extra

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for the code layout, the coding style, building instructions and how to run the tests.
