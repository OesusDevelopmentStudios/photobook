/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "FolderScanner.hpp"

#include <QDir>
#include <QFileInfo>

#include "hlp/MediaFiles.hpp"

namespace
{

using photobook::local_media::isReadableImage;
using photobook::local_media::isVideo;

// Without QDir::Hidden, hidden files and folders are left out; QDir::NoSymLinks leaves out links.
void collectMedia(const QString& folderPath,
                  bool includeSubfolders,
                  const QSet<QString>& readableMimeTypes,
                  QStringList& imagePaths)
{
    const QDir folder(folderPath);
    for (const QFileInfo& entry : folder.entryInfoList(QDir::Files | QDir::Readable | QDir::NoSymLinks))
    {
        if (isReadableImage(entry, readableMimeTypes) || isVideo(entry))
        {
            imagePaths.append(entry.absoluteFilePath());
        }
    }

    if (includeSubfolders)
    {
        for (const QFileInfo& subfolder : folder.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks))
        {
            collectMedia(subfolder.absoluteFilePath(), true, readableMimeTypes, imagePaths);
        }
    }
}

}  // namespace

namespace photobook::local_media
{

FolderScanner::~FolderScanner() = default;

QStringList findMedia(const QString& folderPath, bool includeSubfolders)
{
    QStringList imagePaths;
    collectMedia(folderPath, includeSubfolders, readableImageMimeTypes(), imagePaths);
    sortNaturally(imagePaths);
    return imagePaths;
}

}  // namespace photobook::local_media
