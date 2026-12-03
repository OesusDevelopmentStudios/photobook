/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include "Uploader.hpp"

namespace photobook::uploader
{

// Originals go to the desktop's trash (local_media's); dropped web images are fetched with webFetcher.
std::unique_ptr<Uploader> createUploader(connection::Connection* connection,
                                         tag_editor::UploadTagEditor* tagEditor,
                                         local_media::WebMediaFetcher* webFetcher);

}  // namespace photobook::uploader
