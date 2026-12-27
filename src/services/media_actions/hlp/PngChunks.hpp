/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <optional>

#include <QByteArray>
#include <QList>

namespace photobook::media_actions
{

// One of the parts a PNG file is made of
struct PngChunk
{
    QByteArray type;  // four letters
    QByteArray data;
};

// Nothing if the file is not a PNG or is cut off
std::optional<QList<PngChunk>> pngChunks(const QByteArray& file);
QByteArray pngFile(const QList<PngChunk>& chunks);

// Whether Qt writes the PNG again without losing a part of the image: not an animation, and not a grey image with a
// colour profile that Qt would write as a coloured one, which the profile does not fit.
bool isKeptByQt(const QByteArray& png);

// The PNG `turned`, as Qt wrote it, with everything `original` says beside its pixels (text, EXIF data, colours,
// resolution), except what only fits the old ones. Nothing if one of them is damaged.
std::optional<QByteArray> withInformationOf(const QByteArray& original, const QByteArray& turned, bool sidesSwapped);

}  // namespace photobook::media_actions
