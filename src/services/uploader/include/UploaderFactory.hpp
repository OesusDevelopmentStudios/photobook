/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>

#include "Uploader.hpp"

namespace photobook::uploader
{

// Originals go to the desktop's trash: through KIO, or in a Flatpak through the Trash portal (KIO for other drives).
std::unique_ptr<Uploader> createUploader(connection::Connection* connection, tag_editor::UploadTagEditor* tagEditor);

}  // namespace photobook::uploader
