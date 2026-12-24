/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "impl/QtMediaLoader.hpp"

#include <optional>

#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QMimeDatabase>

#include "hlp/ExifInfo.hpp"
#include "hlp/VideoRecordingTime.hpp"

namespace
{

using photobook::local_media::MediaLoadError;

std::optional<MediaLoadError> findFileAccessProblem(const QFileInfo& fileInfo)
{
    if (!fileInfo.exists())
    {
        return MediaLoadError::FileNotFound;
    }

    if (!fileInfo.isFile())
    {
        return MediaLoadError::NotAFile;
    }

    if (!fileInfo.isReadable())
    {
        return MediaLoadError::PermissionDenied;
    }

    return std::nullopt;
}

QSize readStoredSize(QImageReader& reader)
{
    const QSize sizeFromHeader = reader.size();
    if (!sizeFromHeader.isEmpty())
    {
        return sizeFromHeader;
    }

    const QImage decodedImage = reader.read();
    if (decodedImage.isNull())
    {
        return {};
    }

    return decodedImage.size();
}

// From the content, as a file name may be missing or wrong. The content does not always tell the exact type, though: a
// Matroska file may hold a video or only sound. The name's type is taken when it is a kind of what the content says.
QMimeType detectMimeType(const QString& filePath)
{
    const QMimeDatabase mimeDatabase;
    const QMimeType byContent = mimeDatabase.mimeTypeForFile(filePath, QMimeDatabase::MatchContent);
    const QMimeType byName = mimeDatabase.mimeTypeForFile(filePath, QMimeDatabase::MatchExtension);
    return !byContent.isDefault() && byName.inherits(byContent.name()) ? byName : byContent;
}

// Rotating by 90° or 270° swaps width and height. Both rotations include the Rotate90 flag.
QSize applyTransformationToSize(const QSize& storedSize, QImageIOHandler::Transformations transformation)
{
    const bool swapsWidthAndHeight = transformation.testFlag(QImageIOHandler::TransformationRotate90);
    return swapsWidthAndHeight ? storedSize.transposed() : storedSize;
}

}  // namespace

namespace photobook::local_media
{

std::expected<MediaInfo, MediaLoadError> QtMediaLoader::loadInfo(const QString& filePath) const
{
    const QFileInfo fileInfo(filePath);
    if (const auto accessProblem = findFileAccessProblem(fileInfo))
    {
        return std::unexpected(*accessProblem);
    }

    MediaInfo info;
    info.filePath = fileInfo.absoluteFilePath();

    const QMimeType mimeType = detectMimeType(info.filePath);
    if (isVideoType(mimeType))
    {
        info.mimeType = mimeType.name();
        info.video = true;
        info.captureDate = readVideoRecordingTime(info.filePath);
        return info;
    }

    QImageReader reader(info.filePath);
    reader.setDecideFormatFromContent(true);  // file names can be missing or have the wrong extension
    reader.setAutoTransform(false);           // we want the size as stored; the orientation is applied below

    if (!reader.canRead())
    {
        return std::unexpected(MediaLoadError::UnsupportedFormat);
    }

    const QSize storedSize = readStoredSize(reader);
    if (storedSize.isEmpty())
    {
        return std::unexpected(MediaLoadError::InvalidImageData);
    }

    info.displaySize = applyTransformationToSize(storedSize, reader.transformation());
    info.mimeType = mimeType.name();
    info.animated = reader.supportsAnimation() && reader.imageCount() > 1;

    const ExifInfo exif = readExifInfo(info.filePath);
    info.captureDate = exif.captureDate;
    info.cameraMake = exif.cameraMake;
    info.cameraModel = exif.cameraModel;
    info.software = exif.software;
    if (info.software.isEmpty() && mimeType.inherits(QStringLiteral("image/png")))
    {
        // Drawing programs name themselves in the PNG's own text.
        info.software = tidiedText(reader.text(QStringLiteral("Software")));
    }

    return info;
}

QDateTime QtMediaLoader::readCaptureDate(const QString& filePath) const
{
    return isVideoType(detectMimeType(filePath)) ? readVideoRecordingTime(filePath)
                                                 : readExifInfo(filePath).captureDate;
}

}  // namespace photobook::local_media
