/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <algorithm>
#include <atomic>

#include <QHash>
#include <QSemaphore>
#include <QStringList>

#include "FolderScanner.hpp"

namespace photobook::fakes
{

// Returns the listing the test set for a folder, none for any other, reversed for date order so that a changed
// order is visible. Each listing first passes the gate, open unless a test takes its permits to hold listings back
// and decide when they finish. Called from a background thread.
class FakeFolderScanner : public local_media::FolderScanner
{
public:
    static constexpr int openGate = 1000;

    QStringList listMedia(const QString& folderPath, const local_media::Sorting& sorting) const override
    {
        gate.acquire();
        ++listingCount;
        lastSortOrder = sorting.order;
        QStringList imagePaths = listings.value(folderPath);
        if (sorting.order == local_media::SortOrder::Date)
        {
            std::ranges::reverse(imagePaths);
        }

        return imagePaths;
    }

    mutable QSemaphore gate{openGate};
    QHash<QString, QStringList> listings;  // set up before any listing starts
    mutable std::atomic<int> listingCount = 0;
    mutable std::atomic<local_media::SortOrder> lastSortOrder = local_media::SortOrder::Name;
};

}  // namespace photobook::fakes
