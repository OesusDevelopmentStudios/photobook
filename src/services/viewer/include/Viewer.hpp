/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>
#include <optional>

#include <QDateTime>
#include <QObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QUrl>

#include "MediaLoader.hpp"

namespace photobook::viewer
{

class Viewer : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY currentMediaChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY currentMediaChanged)
    Q_PROPERTY(QUrl mediaSource READ mediaSource NOTIFY currentMediaChanged)
    Q_PROPERTY(QSize mediaDisplaySize READ mediaDisplaySize NOTIFY currentMediaChanged)
    Q_PROPERTY(bool imageAnimated READ imageAnimated NOTIFY currentMediaChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY currentMediaChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY currentMediaChanged)  // e.g. dropped web media on their way

    Q_PROPERTY(bool fromLibrary READ isFromLibrary NOTIFY detailsChanged)
    Q_PROPERTY(bool video READ isVideo NOTIFY currentMediaChanged)
    Q_PROPERTY(QString mimeType READ mimeType NOTIFY detailsChanged)
    Q_PROPERTY(qint64 fileSize READ fileSize NOTIFY detailsChanged)
    Q_PROPERTY(QDateTime takenAt READ takenAt NOTIFY detailsChanged)
    Q_PROPERTY(TakenAtSource takenAtSource READ takenAtSource NOTIFY detailsChanged)
    Q_PROPERTY(QString camera READ camera NOTIFY detailsChanged)
    Q_PROPERTY(QString software READ software NOTIFY detailsChanged)
    Q_PROPERTY(QDateTime importedAt READ importedAt NOTIFY detailsChanged)
    Q_PROPERTY(QString location READ location NOTIFY detailsChanged)

public:
    enum class TakenAtSource
    {
        Unknown,     // a local file without a date in it
        Taken,       // the photo's own EXIF date, or a video's own recording time
        FileDate,    // the file's modification time, as the uploading computer saw it
        ImportTime,  // neither was known when it came into the library
    };
    Q_ENUM(TakenAtSource)

    struct MediaDetails
    {
        QString fileName;
        QSize displaySize;  // after the EXIF orientation
        QString mimeType;
        qint64 fileSize = 0;
        QDateTime takenAt;  // invalid if not known
        TakenAtSource takenAtSource = TakenAtSource::Unknown;
        // As the file names them; empty where it does not
        QString cameraMake;
        QString cameraModel;
        QString software;
        QDateTime importedAt;  // into the library; invalid for local files
        QString location;      // the folder, or the place in the server's library
        // The video plays over its poster frame, the image shown. A local video has no poster, and its size is
        // known once the player has opened it.
        bool video = false;
    };

    explicit Viewer(std::unique_ptr<local_media::MediaLoader> mediaLoader, QObject* parent = nullptr);
    ~Viewer() override;

    Q_INVOKABLE void openFile(const QString& filePath);
    // Loaded from fileUrl by the page; the MIME type tells whether it may be animated.
    void openServerMedia(const QUrl& fileUrl, const MediaDetails& details);
    // After the file changed, e.g. a saved rotation: imageFileChanged() tells the page to load it again, not from
    // its cache.
    void reloadImage();
    // The image itself stays, so the view keeps its zoom.
    void updateDetails(const MediaDetails& details);
    // Nothing shown yet: a file named fileName is on its way. Opening anything ends it, and so does showFailure().
    void showLoading(const QString& fileName);
    void showFailure(const QString& fileName, const QString& message);
    void stopLoading();  // nothing shown then
    // The player opened the local video on screen and found its size, rotation applied. currentMediaChanged() tells
    // the view to fit it.
    Q_INVOKABLE void setVideoDisplaySize(QSize displaySize);

    bool hasMedia() const;
    QString fileName() const;        // also set when opening failed, for the error message
    QUrl mediaSource() const;        // the file; for a library video its poster
    QSize mediaDisplaySize() const;  // empty for a local video until its size is known
    bool imageAnimated() const;
    QString errorMessage() const;  // empty when it opened
    bool isLoading() const;

    bool isFromLibrary() const;
    bool isVideo() const;
    QString mimeType() const;
    qint64 fileSize() const;
    QDateTime takenAt() const;
    TakenAtSource takenAtSource() const;
    QString camera() const;    // maker and model; empty if not known
    QString software() const;  // empty if not known, or only a camera's firmware
    QDateTime importedAt() const;
    QString location() const;

Q_SIGNALS:
    void currentMediaChanged();  // also changes the details; also when a local video's size becomes known
    void imageFileChanged();     // the same file, changed
    void detailsChanged();

private:
    struct ShownMedia
    {
        QUrl source;
        bool animated = false;
        bool fromLibrary = false;
        MediaDetails details;
    };

    std::unique_ptr<local_media::MediaLoader> m_mediaLoader;
    std::optional<ShownMedia> m_current;
    QString m_fileName;
    QString m_errorMessage;
    bool m_loading = false;
};

}  // namespace photobook::viewer
