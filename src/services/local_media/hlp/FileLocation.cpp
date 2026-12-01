/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "hlp/FileLocation.hpp"

#include <KMountPoint>
#include <QDir>
#include <QFileInfo>

namespace photobook::local_media
{

FileLocation locateFile(const QString& filePath)
{
    // KIO's trash compares the device of the path's mount (not the file's st_dev) with that of the home folder's.
    // In the sandbox the app's data folder is a mount of its own on the home device, so mount points would not do.
    const KMountPoint::List mounts = KMountPoint::currentMountPoints();
    const KMountPoint::Ptr mount = mounts.findByPath(filePath);
    const KMountPoint::Ptr home = mounts.findByPath(QDir::homePath());
    // The document portal is reached through a link (/run/user/<uid>/doc), so only the resolved folder shows its mount.
    const KMountPoint::Ptr folder =
        mounts.findByPath(QFileInfo(QFileInfo(filePath).absolutePath()).canonicalFilePath());

    return {
        // Unknown counts as home, so the file is never sent where it might not be seen again.
        .onHomeDevice = !mount || !home || mount->deviceId() == home->deviceId(),
        .inDocumentPortal = folder && folder->mountType() == QLatin1String("fuse.portal"),
    };
}

}  // namespace photobook::local_media
