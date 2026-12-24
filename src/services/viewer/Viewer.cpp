/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "Viewer.hpp"

#include <QFileInfo>
#include <QVariantMap>

#include "hlp/CameraText.hpp"

namespace
{

using photobook::viewer::Viewer;

// Formats whose files may hold an animation. Only the file itself can tell; a still one shows as well.
bool mayBeAnimated(const QString& mimeType)
{
    return mimeType == QLatin1String("image/gif") || mimeType == QLatin1String("image/webp");
}

Viewer::MediaDetails detailsOf(const photobook::local_media::MediaInfo& info)
{
    const QFileInfo file(info.filePath);
    Viewer::MediaDetails details;
    details.fileName = file.fileName();
    details.displaySize = info.displaySize;
    details.mimeType = info.mimeType;
    details.fileSize = file.size();
    details.takenAt = info.captureDate;
    details.takenAtSource = info.captureDate.isValid() ? Viewer::TakenAtSource::Taken : Viewer::TakenAtSource::Unknown;
    details.cameraMake = info.cameraMake;
    details.cameraModel = info.cameraModel;
    details.software = info.software;
    details.location = file.path();
    details.video = info.video;
    return details;
}

}  // namespace

namespace photobook::viewer
{

Viewer::Viewer(std::unique_ptr<local_media::MediaLoader> mediaLoader, QObject* parent)
    : QObject(parent)
    , m_mediaLoader(std::move(mediaLoader))
{}

Viewer::~Viewer() = default;

void Viewer::openFile(const QString& filePath)
{
    const auto result = m_mediaLoader->loadInfo(filePath);

    m_fileName = QFileInfo(filePath).fileName();
    m_loading = false;
    if (result.has_value())
    {
        m_current = ShownMedia{QUrl::fromLocalFile(result->filePath), result->animated, false, detailsOf(*result)};
        m_errorMessage.clear();
    }
    else
    {
        m_current.reset();
        m_errorMessage = local_media::describeError(result.error());
    }

    Q_EMIT currentMediaChanged();
    Q_EMIT detailsChanged();
}

void Viewer::openServerMedia(const QUrl& fileUrl, const MediaDetails& details)
{
    m_fileName = details.fileName;
    m_current = ShownMedia{fileUrl, mayBeAnimated(details.mimeType), true, details};
    m_errorMessage.clear();
    m_loading = false;
    Q_EMIT currentMediaChanged();
    Q_EMIT detailsChanged();
}

void Viewer::showLoading(const QString& fileName)
{
    m_fileName = fileName;
    m_current.reset();
    m_errorMessage.clear();
    m_loading = true;
    Q_EMIT currentMediaChanged();
    Q_EMIT detailsChanged();
}

void Viewer::showFailure(const QString& fileName, const QString& message)
{
    m_fileName = fileName;
    m_current.reset();
    m_errorMessage = message;
    m_loading = false;
    Q_EMIT currentMediaChanged();
    Q_EMIT detailsChanged();
}

void Viewer::stopLoading()
{
    if (m_loading)
    {
        m_loading = false;
        Q_EMIT currentMediaChanged();
    }
}

void Viewer::reloadImage()
{
    if (!hasMedia() || m_current->fromLibrary)
    {
        return;
    }

    openFile(m_current->source.toLocalFile());
    Q_EMIT imageFileChanged();
}

void Viewer::updateDetails(const MediaDetails& details)
{
    if (hasMedia() && m_current->fromLibrary)
    {
        m_current->details = details;
        Q_EMIT detailsChanged();
    }
}

void Viewer::setVideoDisplaySize(QSize displaySize)
{
    if (!isVideo() || isFromLibrary() || displaySize.isEmpty() || displaySize == mediaDisplaySize())
    {
        return;
    }

    m_current->details.displaySize = displaySize;
    Q_EMIT currentMediaChanged();
    Q_EMIT detailsChanged();
}

bool Viewer::hasMedia() const
{
    return m_current.has_value();
}

QString Viewer::fileName() const
{
    return m_fileName;
}

QUrl Viewer::mediaSource() const
{
    return hasMedia() ? m_current->source : QUrl();
}

QSize Viewer::mediaDisplaySize() const
{
    return hasMedia() ? m_current->details.displaySize : QSize();
}

bool Viewer::imageAnimated() const
{
    return hasMedia() && m_current->animated;
}

QString Viewer::errorMessage() const
{
    return m_errorMessage;
}

bool Viewer::isLoading() const
{
    return m_loading;
}

bool Viewer::isFromLibrary() const
{
    return hasMedia() && m_current->fromLibrary;
}

bool Viewer::isVideo() const
{
    return hasMedia() && m_current->details.video;
}

QString Viewer::mimeType() const
{
    return hasMedia() ? m_current->details.mimeType : QString();
}

qint64 Viewer::fileSize() const
{
    return hasMedia() ? m_current->details.fileSize : 0;
}

QDateTime Viewer::takenAt() const
{
    return hasMedia() ? m_current->details.takenAt : QDateTime();
}

Viewer::TakenAtSource Viewer::takenAtSource() const
{
    return hasMedia() ? m_current->details.takenAtSource : TakenAtSource::Unknown;
}

QString Viewer::camera() const
{
    return hasMedia() ? cameraText(m_current->details.cameraMake, m_current->details.cameraModel) : QString();
}

QString Viewer::software() const
{
    if (!hasMedia() || (!camera().isEmpty() && isFirmware(m_current->details.software)))
    {
        return {};
    }

    return m_current->details.software;
}

QDateTime Viewer::importedAt() const
{
    return hasMedia() ? m_current->details.importedAt : QDateTime();
}

QString Viewer::location() const
{
    return hasMedia() ? m_current->details.location : QString();
}

}  // namespace photobook::viewer
