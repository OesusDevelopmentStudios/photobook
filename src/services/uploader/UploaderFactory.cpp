/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "UploaderFactory.hpp"

#include "LocalMediaFactory.hpp"

namespace photobook::uploader
{

std::unique_ptr<Uploader> createUploader(connection::Connection* connection,
                                         tag_editor::UploadTagEditor* tagEditor,
                                         local_media::WebMediaFetcher* webFetcher)
{
    return std::make_unique<Uploader>(connection, tagEditor, local_media::createTrash(), webFetcher);
}

}  // namespace photobook::uploader
