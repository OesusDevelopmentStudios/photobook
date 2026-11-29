/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "hlp/VideoRecordingTime.hpp"

#include <optional>

#include <QFile>
#include <QList>
#include <QRegularExpression>
#include <QTimeZone>
#include <QtEndian>

namespace
{

// A metadata box larger than this is not read: the dates are in small ones.
constexpr qint64 maximumMetadataBytes = 1024 * 1024;
// So a damaged file cannot keep the reader busy
constexpr int maximumEntriesPerLevel = 10000;

// MP4 and QuickTime (ISO base media files): a file is a sequence of boxes, some of which hold boxes themselves.

struct Box
{
    QByteArray type;
    qint64 contentStart = 0;  // after the box's header
    qint64 end = 0;
};

// The boxes directly in [start, end) of the file; stops at the first one that does not fit.
QList<Box> readBoxes(QFile& file, qint64 start, qint64 end)
{
    QList<Box> boxes;
    qint64 position = start;
    while (position + 8 <= end && boxes.size() < maximumEntriesPerLevel && file.seek(position))
    {
        const QByteArray header = file.read(16);
        if (header.size() < 8)
        {
            break;
        }

        quint64 size = qFromBigEndian<quint32>(header.constData());
        qint64 headerSize = 8;
        if (size == 1)  // the size follows as 64 bits
        {
            if (header.size() < 16)
            {
                break;
            }

            size = qFromBigEndian<quint64>(header.constData() + 8);
            headerSize = 16;
        }
        else if (size == 0)  // up to the end
        {
            size = static_cast<quint64>(end - position);
        }

        if (size < static_cast<quint64>(headerSize) || size > static_cast<quint64>(end - position))
        {
            break;
        }

        boxes.append(Box{header.mid(4, 4), position + headerSize, position + static_cast<qint64>(size)});
        position += static_cast<qint64>(size);
    }

    return boxes;
}

std::optional<Box> findBox(const QList<Box>& boxes, const QByteArray& type)
{
    for (const Box& box : boxes)
    {
        if (box.type == type)
        {
            return box;
        }
    }

    return std::nullopt;
}

QByteArray readContent(QFile& file, const Box& box)
{
    if (box.end - box.contentStart > maximumMetadataBytes || !file.seek(box.contentStart))
    {
        return {};
    }

    return file.read(box.end - box.contentStart);
}

// mvhd: version and flags, then the creation time in seconds since 1904, in UTC (32 bits, or 64 in version 1)
QDateTime movieHeaderTime(const QByteArray& content)
{
    constexpr qint64 secondsFrom1904To1970 = 2082844800;
    if (content.size() < 8)
    {
        return {};
    }

    qint64 seconds = 0;
    if (content.at(0) == 1)
    {
        if (content.size() < 12)
        {
            return {};
        }

        seconds = qFromBigEndian<qint64>(content.constData() + 4);
    }
    else
    {
        seconds = qFromBigEndian<quint32>(content.constData() + 4);
        if (seconds > 0 && seconds < secondsFrom1904To1970)  // as FFmpeg does: some cameras count from 1970
        {
            seconds += secondsFrom1904To1970;
        }
    }

    if (seconds <= 0)
    {
        return {};
    }

    return QDateTime::fromSecsSinceEpoch(seconds - secondsFrom1904To1970, QTimeZone::UTC);
}

// E.g. "2025-07-14T18:03:05+0200"; some files give two, separated by ";". Only with its offset from UTC, as the server
// takes it; the local time it gives is returned, as an EXIF date would be.
QDateTime parseAppleDate(const QString& text)
{
    static const QRegularExpression pattern(
        QStringLiteral("^(\\d{4}-\\d{2}-\\d{2})T(\\d{2}:\\d{2}:\\d{2})(\\.\\d+)?(Z|[+-]\\d{2}:?\\d{2})$"));
    const QRegularExpressionMatch match = pattern.match(text.section(QLatin1Char(';'), 0, 0).trimmed());
    if (!match.hasMatch())
    {
        return {};
    }

    return QDateTime(QDate::fromString(match.captured(1), Qt::ISODate),
                     QTime::fromString(match.captured(2), Qt::ISODate));
}

// Apple's metadata: a list of key names ("keys") and the values, each in a box named after its key's number ("ilst").
QDateTime appleCreationDate(QFile& file, const Box& meta)
{
    // QuickTime's meta box holds its boxes at once, the ISO one after four bytes of version and flags.
    QList<Box> children = readBoxes(file, meta.contentStart, meta.end);
    if (!findBox(children, "hdlr").has_value())
    {
        children = readBoxes(file, meta.contentStart + 4, meta.end);
    }

    const std::optional<Box> keys = findBox(children, "keys");
    const std::optional<Box> items = findBox(children, "ilst");
    if (!keys.has_value() || !items.has_value())
    {
        return {};
    }

    // Version and flags, the number of keys, then each key: its size, its namespace, its name
    const QByteArray keyList = readContent(file, *keys);
    quint32 keyNumber = 0;
    quint32 creationDateKey = 0;
    for (qint64 position = 8; position + 8 <= keyList.size() && creationDateKey == 0;)
    {
        const quint32 size = qFromBigEndian<quint32>(keyList.constData() + position);
        if (size < 8 || size > keyList.size() - position)
        {
            return {};
        }

        ++keyNumber;
        if (keyList.mid(position + 8, size - 8) == "com.apple.quicktime.creationdate")
        {
            creationDateKey = keyNumber;
        }

        position += size;
    }

    if (creationDateKey == 0)
    {
        return {};
    }

    QByteArray itemType(4, '\0');
    qToBigEndian(creationDateKey, itemType.data());
    const std::optional<Box> item = findBox(readBoxes(file, items->contentStart, items->end), itemType);
    if (!item.has_value())
    {
        return {};
    }

    // data: its type (1 = UTF-8 text), a locale, then the value
    const std::optional<Box> data = findBox(readBoxes(file, item->contentStart, item->end), "data");
    const QByteArray value = data.has_value() ? readContent(file, *data) : QByteArray();
    if (value.size() < 8 || qFromBigEndian<quint32>(value.constData()) != 1)
    {
        return {};
    }

    return parseAppleDate(QString::fromUtf8(value.mid(8)));
}

QDateTime isoMediaRecordingTime(QFile& file)
{
    const std::optional<Box> movie = findBox(readBoxes(file, 0, file.size()), "moov");
    if (!movie.has_value())
    {
        return {};
    }

    // Apple devices put their metadata in the movie box, FFmpeg in its user data box; FFmpeg reads both.
    const QList<Box> movieBoxes = readBoxes(file, movie->contentStart, movie->end);
    QList<Box> metaBoxes;
    if (const std::optional<Box> meta = findBox(movieBoxes, "meta"))
    {
        metaBoxes.append(*meta);
    }

    if (const std::optional<Box> userData = findBox(movieBoxes, "udta"))
    {
        if (const std::optional<Box> meta = findBox(readBoxes(file, userData->contentStart, userData->end), "meta"))
        {
            metaBoxes.append(*meta);
        }
    }

    for (const Box& meta : std::as_const(metaBoxes))
    {
        const QDateTime localTime = appleCreationDate(file, meta);
        if (localTime.isValid())
        {
            return localTime;
        }
    }

    const std::optional<Box> header = findBox(movieBoxes, "mvhd");
    return header.has_value() ? movieHeaderTime(readContent(file, *header)) : QDateTime();
}

// Matroska and WebM (EBML): elements of an ID and a size, each written in a variable number of bytes.

constexpr quint32 ebmlHeaderId = 0x1A45DFA3;
constexpr quint32 segmentId = 0x18538067;
constexpr quint32 segmentInfoId = 0x1549A966;
constexpr quint32 clusterId = 0x1F43B675;
constexpr quint32 dateUtcId = 0x4461;

struct Element
{
    quint32 id = 0;
    qint64 dataStart = 0;
    std::optional<qint64> size;  // none: unknown, up to the end of what holds it
};

// The length of a variable-size number from its first byte: one more than its leading zero bits
int variableLength(quint8 firstByte)
{
    for (int length = 1; length <= 8; ++length)
    {
        if ((firstByte & (0x80 >> (length - 1))) != 0)
        {
            return length;
        }
    }

    return 0;
}

std::optional<Element> readElement(QFile& file, qint64 position)
{
    if (!file.seek(position))
    {
        return std::nullopt;
    }

    const QByteArray bytes = file.read(12);
    const auto byteAt = [&](qsizetype index) { return static_cast<quint8>(bytes.at(index)); };
    if (bytes.isEmpty())
    {
        return std::nullopt;
    }

    // The ID keeps its length marker, as the specification writes IDs.
    const int idLength = variableLength(byteAt(0));
    if (idLength == 0 || idLength > 4 || bytes.size() <= idLength)
    {
        return std::nullopt;
    }

    Element element;
    for (int index = 0; index < idLength; ++index)
    {
        element.id = (element.id << 8) | byteAt(index);
    }

    const int sizeLength = variableLength(byteAt(idLength));
    if (sizeLength == 0 || bytes.size() < idLength + sizeLength)
    {
        return std::nullopt;
    }

    const auto firstSizeBits = static_cast<quint8>(0xFF >> sizeLength);
    quint64 size = byteAt(idLength) & firstSizeBits;
    bool allOnes = size == firstSizeBits;
    for (int index = 1; index < sizeLength; ++index)
    {
        size = (size << 8) | byteAt(idLength + index);
        allOnes = allOnes && byteAt(idLength + index) == 0xFF;
    }

    element.dataStart = position + idLength + sizeLength;
    if (!allOnes)
    {
        if (size > static_cast<quint64>(file.size() - element.dataStart))
        {
            return std::nullopt;
        }

        element.size = static_cast<qint64>(size);
    }

    return element;
}

// DateUTC: nanoseconds since 2001, in UTC
QDateTime segmentDate(QFile& file, const Element& info)
{
    const qint64 end = info.dataStart + *info.size;
    qint64 position = info.dataStart;
    for (int count = 0; position < end && count < maximumEntriesPerLevel; ++count)
    {
        const std::optional<Element> element = readElement(file, position);
        if (!element.has_value() || !element->size.has_value())
        {
            return {};
        }

        if (element->id == dateUtcId && *element->size == 8 && file.seek(element->dataStart))
        {
            const QByteArray value = file.read(8);
            if (value.size() < 8)
            {
                return {};
            }

            const qint64 nanoseconds = qFromBigEndian<qint64>(value.constData());
            return QDateTime(QDate(2001, 1, 1), QTime(0, 0), QTimeZone::UTC).addMSecs(nanoseconds / 1000000);
        }

        position = element->dataStart + *element->size;
    }

    return {};
}

QDateTime matroskaRecordingTime(QFile& file)
{
    const std::optional<Element> header = readElement(file, 0);
    if (!header.has_value() || header->id != ebmlHeaderId || !header->size.has_value())
    {
        return {};
    }

    const std::optional<Element> segment = readElement(file, header->dataStart + *header->size);
    if (!segment.has_value() || segment->id != segmentId)
    {
        return {};
    }

    // The segment's information comes before its first cluster of frames.
    const qint64 end = segment->size.has_value() ? segment->dataStart + *segment->size : file.size();
    qint64 position = segment->dataStart;
    for (int count = 0; position < end && count < maximumEntriesPerLevel; ++count)
    {
        const std::optional<Element> element = readElement(file, position);
        if (!element.has_value() || !element->size.has_value() || element->id == clusterId)
        {
            return {};
        }

        if (element->id == segmentInfoId)
        {
            return segmentDate(file, *element);
        }

        position = element->dataStart + *element->size;
    }

    return {};
}

}  // namespace

namespace photobook::image_loader
{

QDateTime readVideoRecordingTime(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
    {
        return {};
    }

    const bool matroska = qFromBigEndian<quint32>(file.peek(4).leftJustified(4, '\0').constData()) == ebmlHeaderId;
    const QDateTime recordingTime = matroska ? matroskaRecordingTime(file) : isoMediaRecordingTime(file);
    return recordingTime.isValid() && recordingTime.date().year() >= 1971 ? recordingTime : QDateTime();
}

}  // namespace photobook::image_loader
