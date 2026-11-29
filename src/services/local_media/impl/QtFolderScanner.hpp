/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include "FolderScanner.hpp"
#include "ImageLoader.hpp"

namespace photobook::local_media
{

class QtFolderScanner : public FolderScanner
{
public:
    explicit QtFolderScanner(std::unique_ptr<const ImageLoader> imageLoader);

    QStringList listImages(const QString& folderPath, const Sorting& sorting) const override;

private:
    void sortByDate(QStringList& imagePaths) const;

    std::unique_ptr<const ImageLoader> m_imageLoader;
};

}  // namespace photobook::local_media
