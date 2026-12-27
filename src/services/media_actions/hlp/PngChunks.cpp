/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "hlp/PngChunks.hpp"

#include <algorithm>
#include <cstdint>

#include <QtEndian>

namespace photobook::media_actions
{

namespace
{

const QByteArray pngStart = QByteArrayLiteral("\x89PNG\r\n\x1a\n");
constexpr qsizetype headerSize = 13;
constexpr char greyType = 0;
constexpr char greyWithAlphaType = 4;

// The checksum after each chunk (CRC-32, as in the PNG specification)
quint32 checksum(const QByteArray& bytes)
{
    quint32 rest = 0xFFFFFFFF;
    for (const char byte : bytes)
    {
        rest ^= static_cast<std::uint8_t>(byte);
        for (int bit = 0; bit < 8; ++bit)
        {
            rest = (rest & 1) != 0 ? (rest >> 1) ^ 0xEDB88320 : rest >> 1;
        }
    }

    return ~rest;
}

QByteArray bigEndian(quint32 number)
{
    QByteArray bytes(sizeof number, Qt::Uninitialized);
    qToBigEndian(number, bytes.data());
    return bytes;
}

bool contains(const QList<PngChunk>& chunks, const char* type)
{
    return std::ranges::contains(chunks, QByteArray(type), &PngChunk::type);
}

char bitDepthOf(const QList<PngChunk>& chunks)
{
    return chunks.first().data.at(8);
}

char colourTypeOf(const QList<PngChunk>& chunks)
{
    return chunks.first().data.at(9);
}

bool isPixelChunk(const QByteArray& type)
{
    return type == "IHDR" || type == "PLTE" || type == "tRNS" || type == "IDAT" || type == "IEND";
}

// What the colours mean, and when they were changed. Unlike the text, these are not marked as safe to copy, but
// turning the pixels leaves them right. PNG wants them before the palette.
bool isColourChunk(const QByteArray& type)
{
    return type == "cHRM" || type == "cICP" || type == "cLLI" || type == "gAMA" || type == "iCCP" || type == "mDCV" ||
           type == "sBIT" || type == "sRGB" || type == "tIME";
}

// PNG's mark for a chunk that stays right when the pixels change: a small fourth letter
bool isSafeToCopy(const QByteArray& type)
{
    return type.at(3) >= 'a' && type.at(3) <= 'z';
}

}  // namespace

std::optional<QList<PngChunk>> pngChunks(const QByteArray& file)
{
    if (!file.startsWith(pngStart))
    {
        return std::nullopt;
    }

    QList<PngChunk> chunks;
    qsizetype offset = pngStart.size();
    while (chunks.isEmpty() || chunks.last().type != "IEND")
    {
        if (file.size() - offset < 12)  // length, type and checksum
        {
            return std::nullopt;
        }

        const qsizetype length = qFromBigEndian<quint32>(file.constData() + offset);
        if (file.size() - offset - 12 < length)
        {
            return std::nullopt;
        }

        chunks.append({file.sliced(offset + 4, 4), file.sliced(offset + 8, length)});
        offset += length + 12;
    }

    if (chunks.first().type != "IHDR" || chunks.first().data.size() != headerSize)
    {
        return std::nullopt;
    }

    return chunks;
}

QByteArray pngFile(const QList<PngChunk>& chunks)
{
    QByteArray file = pngStart;
    for (const PngChunk& chunk : chunks)
    {
        const QByteArray content = chunk.type + chunk.data;
        file += bigEndian(static_cast<quint32>(chunk.data.size())) + content + bigEndian(checksum(content));
    }

    return file;
}

bool isKeptByQt(const QByteArray& png)
{
    const std::optional<QList<PngChunk>> chunks = pngChunks(png);
    if (!chunks.has_value() || contains(*chunks, "acTL"))
    {
        return false;
    }

    // Written with a palette or as RGB
    const bool greyBecomesColour =
        colourTypeOf(*chunks) == greyWithAlphaType ||
        (colourTypeOf(*chunks) == greyType && (bitDepthOf(*chunks) < 8 || contains(*chunks, "tRNS")));
    return !greyBecomesColour || !contains(*chunks, "iCCP");
}

std::optional<QByteArray> withInformationOf(const QByteArray& original, const QByteArray& turned, bool sidesSwapped)
{
    const std::optional<QList<PngChunk>> originalChunks = pngChunks(original);
    const std::optional<QList<PngChunk>> turnedChunks = pngChunks(turned);
    if (!originalChunks.has_value() || !turnedChunks.has_value())
    {
        return std::nullopt;
    }

    QList<PngChunk> colours;
    QList<PngChunk> others;
    for (PngChunk chunk : *originalChunks)
    {
        if (isColourChunk(chunk.type))
        {
            // The significant bits of each channel: of other channels now
            if (chunk.type != "sBIT" || colourTypeOf(*originalChunks) == colourTypeOf(*turnedChunks))
            {
                colours.append(chunk);
            }
        }
        else if (!isPixelChunk(chunk.type) && isSafeToCopy(chunk.type))
        {
            if (chunk.type == "pHYs" && sidesSwapped && chunk.data.size() == 9)  // pixels per unit: across, then down
            {
                chunk.data = chunk.data.sliced(4, 4) + chunk.data.first(4) + chunk.data.last(1);
            }

            others.append(chunk);
        }
    }

    QList<PngChunk> merged;
    bool othersAdded = false;
    for (const PngChunk& chunk : *turnedChunks)
    {
        if (!isPixelChunk(chunk.type))
        {
            continue;
        }

        if (chunk.type == "IDAT" && !othersAdded)
        {
            merged += others;
            othersAdded = true;
        }

        merged.append(chunk);
        if (chunk.type == "IHDR")
        {
            merged += colours;
        }
    }

    return pngFile(merged);
}

}  // namespace photobook::media_actions
