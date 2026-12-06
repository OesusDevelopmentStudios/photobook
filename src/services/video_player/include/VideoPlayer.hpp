/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#pragma once

#include <memory>
#include <optional>

#include <QImage>
#include <QList>
#include <QObject>
#include <QPoint>
#include <QSize>
#include <QTimer>
#include <QUrl>

#include "Connection.hpp"
#include "ServerClient.hpp"
#include "Settings.hpp"
#include "VideoPreview.hpp"

namespace photobook::video_player
{

// The QML image provider that serves a local video's preview sprite (previewSpriteImage()), under image://<this>/
inline constexpr auto previewImageProviderId = "videopreview";

// What the viewer's player plays and how: the address of the video, and the volume, speed, muting and fit the
// user chose. Playing itself is Qt Multimedia's MediaPlayer in QML. A library video is played from a signed URL that
// the server gives for it, as Qt Multimedia cannot send the login token.
class VideoPlayer : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QUrl source READ source NOTIFY sourceChanged)
    Q_PROPERTY(bool waitingForSource READ isWaitingForSource NOTIFY sourceChanged)
    Q_PROPERTY(qint64 startPositionMs READ startPositionMs NOTIFY sourceChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ isMuted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(QList<double> speeds READ speeds CONSTANT)
    Q_PROPERTY(bool startMuted READ startsMuted WRITE setStartMuted NOTIFY startMutedChanged)
    Q_PROPERTY(VideoFit fit READ fit WRITE setFit NOTIFY fitChanged)
    // Frames to show above the scrub bar: one sprite image, frames row by row. A library video's once the server has
    // made them; none for a video it cannot make them for. A local video's as the app makes them, the sprite growing
    // while they come.
    Q_PROPERTY(bool hasPreviews READ hasPreviews NOTIFY previewsChanged)
    Q_PROPERTY(QUrl previewSprite READ previewSprite NOTIFY previewsChanged)
    Q_PROPERTY(QSize previewFrameSize READ previewFrameSize NOTIFY previewsChanged)

public:
    // How a video fits the view
    enum class VideoFit
    {
        ActualSize,  // one video pixel per screen pixel
        Fit,         // the whole video, enlarged or shrunk; bars where the shapes differ
        Fill,        // no bars; the edges are cut off
    };
    Q_ENUM(VideoFit)

    static constexpr double defaultVolume = 1.0;
    static constexpr double defaultSpeed = 1.0;

    VideoPlayer(connection::Connection* connection,
                settings::Settings* settings,
                std::unique_ptr<VideoPreview> localPreview,
                QObject* parent = nullptr);
    ~VideoPlayer() override;

    void openLibraryVideo(int imageId);
    void openLocalVideo(const QString& filePath);
    void close();

    // QML's MediaPlayer could not play the source; positionMs is where it was. A library video's URL may have
    // expired or been refused, so it gets one new URL and goes on from there. Otherwise the message is shown.
    // Acts once the event loop runs again, after the player's signal.
    Q_INVOKABLE void reportPlaybackError(const QString& message, qint64 positionMs);

    // A time in the video as the controls show it, e.g. "3:42"
    Q_INVOKABLE QString timeText(qint64 milliseconds) const;
    // Where in the sprite the frame nearest that time begins; (0, 0) without previews. For a local video the nearest
    // frame made so far.
    Q_INVOKABLE QPoint previewFrameOffset(qint64 positionMs) const;
    // The local video's sprite as previewSprite names it; null for a library video
    QImage previewSpriteImage() const;

    QUrl source() const;  // empty while waiting for a URL, after an error and when closed
    bool isWaitingForSource() const;
    qint64 startPositionMs() const;  // where to start: 0, or where a refused URL stopped
    QString errorMessage() const;

    double volume() const;
    void setVolume(double volume);  // 0 to 1; remembered
    bool isMuted() const;
    void setMuted(bool muted);  // for this video; the next one starts as startMuted says
    double speed() const;
    void setSpeed(double speed);  // one of speeds(); remembered
    QList<double> speeds() const;
    bool startsMuted() const;
    void setStartMuted(bool muted);  // remembered
    VideoFit fit() const;
    void setFit(VideoFit fit);  // remembered
    bool hasPreviews() const;
    QUrl previewSprite() const;
    QSize previewFrameSize() const;

Q_SIGNALS:
    void sourceChanged();
    void errorMessageChanged();
    void volumeChanged();
    void mutedChanged();
    void speedChanged();
    void startMutedChanged();
    void fitChanged();
    void previewsChanged();

private:
    void requestStreamUrl(qint64 startPositionMs);
    void setSource(const QUrl& source, qint64 startPositionMs);
    void setErrorMessage(const QString& message);
    void requestStoryboard();
    void setStoryboard(std::optional<server_client::Storyboard> storyboard);
    bool showsLocalPreviews() const;
    void localPreviewsChanged();
    void closeLocalPreview();

    connection::Connection* m_connection;
    settings::Settings* m_settings;
    QUrl m_source;
    qint64 m_startPositionMs = 0;
    QString m_errorMessage;
    int m_libraryImageId = 0;  // 0: a local video, or none
    bool m_waitingForSource = false;
    bool m_askedAgain = false;  // the open library video got its one new URL already
    int m_openCount = 0;        // which open an answer belongs to; an older one's answer is ignored
    double m_volume = defaultVolume;
    bool m_muted = false;
    double m_speed = defaultSpeed;
    bool m_startMuted = false;
    VideoFit m_fit = VideoFit::Fit;
    std::optional<server_client::Storyboard> m_storyboard;
    std::unique_ptr<VideoPreview> m_localPreview;
    bool m_localVideo = false;
    int m_localSpriteVersion = 0;  // part of the sprite's URL, so QML loads it again when frames came
    QTimer m_localSpriteDelay;     // frames come often: the sprite is made again at most this often
};

}  // namespace photobook::video_player
