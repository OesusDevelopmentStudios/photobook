/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "hlp/ExifInfo.hpp"

#include <algorithm>
#include <array>
#include <exception>
#include <string>

#include <QFile>
#include <QStringDecoder>

#include <exiv2/exiv2.hpp>

#include "Exiv2Setup.hpp"

namespace
{

// Tried in this order. Exif.Image.DateTime is left out: it is when the file was last edited.
constexpr std::array captureDateKeys{"Exif.Photo.DateTimeOriginal", "Exif.Photo.DateTimeDigitized"};

// EXIF date format, e.g. "2024:07:14 18:30:05"
const QString exifDateFormat = QStringLiteral("yyyy:MM:dd HH:mm:ss");

QDateTime parseExifDate(const std::string& value)
{
    return QDateTime::fromString(QString::fromStdString(value).trimmed(), exifDateFormat);
}

QDateTime findCaptureDate(const Exiv2::ExifData& exifData)
{
    for (const char* key : captureDateKeys)
    {
        const auto entry = exifData.findKey(Exiv2::ExifKey(key));
        if (entry == exifData.end())
        {
            continue;
        }

        const QDateTime captureDate = parseExifDate(entry->toString());
        if (captureDate.isValid())
        {
            return captureDate;
        }
    }

    return {};
}

// EXIF does not say how its text is encoded: UTF-8 as written today, else Latin-1.
QString decodeText(const std::string& text)
{
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString decoded = decoder.decode(QByteArrayView(text));
    return decoder.hasError() ? QString::fromLatin1(text) : decoded;
}

QString findText(const Exiv2::ExifData& exifData, const char* key)
{
    const auto entry = exifData.findKey(Exiv2::ExifKey(key));
    if (entry == exifData.end() || entry->typeId() != Exiv2::asciiString)
    {
        return {};
    }

    return photobook::local_media::tidiedText(decodeText(entry->toString()));
}

}  // namespace

namespace photobook::local_media
{

ExifInfo readExifInfo(const QString& filePath)
{
    initializeExiv2Once();

    try
    {
        const auto image = Exiv2::ImageFactory::open(QFile::encodeName(filePath).toStdString());
        image->readMetadata();
        const Exiv2::ExifData& exifData = image->exifData();
        return {
            .captureDate = findCaptureDate(exifData),
            .cameraMake = findText(exifData, "Exif.Image.Make"),
            .cameraModel = findText(exifData, "Exif.Image.Model"),
            .software = findText(exifData, "Exif.Image.Software"),
        };
    }
    catch (const std::exception&)
    {
        return {};  // not a format exiv2 knows, or damaged metadata
    }
}

QString tidiedText(const QString& text)
{
    constexpr std::size_t maximumLength = 200;
    // Whole characters: a QChar can be half of one, which is never printable.
    std::u32string characters = text.toStdU32String();
    std::ranges::replace_if(characters, [](char32_t character) { return !QChar::isPrint(character); }, U' ');

    const QString line = QString::fromStdU32String(characters).simplified();
    return QString::fromStdU32String(line.toStdU32String().substr(0, maximumLength));
}

}  // namespace photobook::local_media
