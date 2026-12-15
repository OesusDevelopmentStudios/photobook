/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include "VideoPlayer.hpp"

#include <algorithm>
#include <chrono>

#include <KLocalizedString>
#include <QTimer>

#include "ServerClient.hpp"
#include "utils/Duration.hpp"

namespace photobook::video_player
{

namespace
{

// As players offer them, slower ones for looking closely
const QList<double> playbackSpeeds{0.25, 0.5, 1.0, 1.25, 1.5, 2.0};

// The words in the settings file
const QString actualSizeWord = QStringLiteral("actual_size");
const QString fitWord = QStringLiteral("fit");
const QString fillWord = QStringLiteral("fill");

VideoPlayer::VideoFit fitFromWord(const std::optional<QString>& word)
{
    if (word == actualSizeWord)
    {
        return VideoPlayer::VideoFit::ActualSize;
    }

    if (word == fillWord)
    {
        return VideoPlayer::VideoFit::Fill;
    }

    return VideoPlayer::VideoFit::Fit;
}

QString wordOf(VideoPlayer::VideoFit fit)
{
    switch (fit)
    {
    case VideoPlayer::VideoFit::ActualSize:
        return actualSizeWord;
    case VideoPlayer::VideoFit::Fill:
        return fillWord;
    case VideoPlayer::VideoFit::Fit:
        break;
    }

    return fitWord;
}

QString cannotPlay(const QString& reason)
{
    return i18nc("@info %1 is the reason", "Cannot play the video: %1", reason);
}

QString reasonOf(const server_client::ApiError& error)
{
    if (error.code == server_client::networkErrorCode)
    {
        return i18nc(
            "@info %1 is the reason, e.g. Connection refused", "the server does not answer (%1)", error.detail);
    }

    return error.detail.isEmpty() ? error.title : error.detail;
}

constexpr std::chrono::milliseconds localSpriteInterval{300};

}  // namespace

VideoPlayer::VideoPlayer(connection::Connection* connection,
                         settings::Settings* settings,
                         std::unique_ptr<VideoPreview> localPreview,
                         QObject* parent)
    : QObject(parent)
    , m_connection(connection)
    , m_settings(settings)
    , m_localPreview(std::move(localPreview))
{
    m_localSpriteDelay.setSingleShot(true);
    m_localSpriteDelay.setInterval(localSpriteInterval);
    connect(&m_localSpriteDelay, &QTimer::timeout, this, [this]() {
        ++m_localSpriteVersion;
        Q_EMIT previewsChanged();
    });
    connect(m_localPreview.get(), &VideoPreview::framesChanged, this, &VideoPlayer::localPreviewsChanged);

    m_volume = std::clamp(m_settings->videoVolume().value_or(defaultVolume), 0.0, 1.0);
    const double storedSpeed = m_settings->videoSpeed().value_or(defaultSpeed);
    m_speed = playbackSpeeds.contains(storedSpeed) ? storedSpeed : defaultSpeed;
    m_startMuted = m_settings->startVideosMuted().value_or(false);
    m_muted = m_startMuted;
    m_fit = fitFromWord(m_settings->videoFit());
}

VideoPlayer::~VideoPlayer() = default;

void VideoPlayer::openLibraryVideo(int mediaId)
{
    ++m_openCount;
    m_libraryVideoId = mediaId;
    m_askedAgain = false;
    closeLocalPreview();
    setErrorMessage({});
    setMuted(m_startMuted);
    requestStreamUrl(0);
    requestStoryboard();
}

void VideoPlayer::openLocalVideo(const QString& filePath)
{
    ++m_openCount;
    m_libraryVideoId = 0;
    m_waitingForSource = false;
    setErrorMessage({});
    setMuted(m_startMuted);
    setStoryboard(std::nullopt);
    m_localVideo = true;
    m_localPreview->open(filePath);
    m_localSpriteDelay.stop();
    ++m_localSpriteVersion;
    Q_EMIT previewsChanged();  // at once: the previous video's frames, if any, are not this one's
    setSource(QUrl::fromLocalFile(filePath), 0);
}

void VideoPlayer::close()
{
    ++m_openCount;
    m_libraryVideoId = 0;
    m_waitingForSource = false;
    setErrorMessage({});
    setStoryboard(std::nullopt);
    closeLocalPreview();
    setSource({}, 0);
}

void VideoPlayer::reportPlaybackError(const QString& message, qint64 positionMs)
{
    // Called from the player's own signal, where changing its source can crash Qt Multimedia: acts after it returns.
    QTimer::singleShot(0, this, [this, message, positionMs, source = m_source]() {
        if (m_source.isEmpty() || m_source != source)
        {
            return;  // an error of a source already left behind
        }

        if (m_libraryVideoId != 0 && !m_askedAgain)
        {
            m_askedAgain = true;
            requestStreamUrl(positionMs);
            return;
        }

        setSource({}, 0);
        setErrorMessage(cannotPlay(message));
    });
}

QString VideoPlayer::timeText(qint64 milliseconds) const
{
    return utils::durationText(milliseconds);
}

QPoint VideoPlayer::previewFrameOffset(qint64 positionMs) const
{
    if (showsLocalPreviews())
    {
        return m_localPreview->frameOffset(m_localPreview->frameIndexNear(positionMs));
    }

    if (!m_storyboard.has_value())
    {
        return {};
    }

    // Frame i shows the video at i × interval: the nearest one, never past the last
    const qint64 nearest = (std::max<qint64>(positionMs, 0) + m_storyboard->intervalMs / 2) / m_storyboard->intervalMs;
    const int index = static_cast<int>(std::min<qint64>(nearest, m_storyboard->frameCount - 1));
    return {index % m_storyboard->columns * m_storyboard->frameSize.width(),
            index / m_storyboard->columns * m_storyboard->frameSize.height()};
}

QImage VideoPlayer::previewSpriteImage() const
{
    return m_localVideo ? m_localPreview->sprite() : QImage();
}

bool VideoPlayer::hasPreviews() const
{
    return m_storyboard.has_value() || showsLocalPreviews();
}

QUrl VideoPlayer::previewSprite() const
{
    if (showsLocalPreviews())
    {
        return QUrl(
            QStringLiteral("image://%1/%2").arg(QLatin1StringView(previewImageProviderId)).arg(m_localSpriteVersion));
    }

    return m_storyboard.has_value() ? m_storyboard->spriteUrl : QUrl();
}

QSize VideoPlayer::previewFrameSize() const
{
    if (showsLocalPreviews())
    {
        return m_localPreview->frameSize();
    }

    return m_storyboard.has_value() ? m_storyboard->frameSize : QSize();
}

bool VideoPlayer::showsLocalPreviews() const
{
    return m_localVideo && m_localPreview->madeCount() > 0;
}

// The first frame shows at once; later ones together, after a moment.
void VideoPlayer::localPreviewsChanged()
{
    if (!m_localVideo)
    {
        return;
    }

    if (m_localPreview->madeCount() == 1)
    {
        m_localSpriteDelay.stop();
        ++m_localSpriteVersion;
        Q_EMIT previewsChanged();
    }
    else if (!m_localSpriteDelay.isActive())
    {
        m_localSpriteDelay.start();
    }
}

void VideoPlayer::closeLocalPreview()
{
    m_localPreview->close();  // its frames are kept for when the video is opened again
    m_localSpriteDelay.stop();
    if (m_localVideo)
    {
        m_localVideo = false;
        Q_EMIT previewsChanged();
    }
}

QUrl VideoPlayer::source() const
{
    return m_source;
}

bool VideoPlayer::isWaitingForSource() const
{
    return m_waitingForSource;
}

qint64 VideoPlayer::startPositionMs() const
{
    return m_startPositionMs;
}

QString VideoPlayer::errorMessage() const
{
    return m_errorMessage;
}

double VideoPlayer::volume() const
{
    return m_volume;
}

void VideoPlayer::setVolume(double volume)
{
    const double limited = std::clamp(volume, 0.0, 1.0);
    if (qFuzzyCompare(limited + 1.0, m_volume + 1.0))
    {
        return;
    }

    m_volume = limited;
    m_settings->setVideoVolume(m_volume);
    Q_EMIT volumeChanged();
}

bool VideoPlayer::isMuted() const
{
    return m_muted;
}

void VideoPlayer::setMuted(bool muted)
{
    if (muted == m_muted)
    {
        return;
    }

    m_muted = muted;
    Q_EMIT mutedChanged();
}

double VideoPlayer::speed() const
{
    return m_speed;
}

void VideoPlayer::setSpeed(double speed)
{
    if (!playbackSpeeds.contains(speed) || speed == m_speed)
    {
        return;
    }

    m_speed = speed;
    m_settings->setVideoSpeed(m_speed);
    Q_EMIT speedChanged();
}

QList<double> VideoPlayer::speeds() const
{
    return playbackSpeeds;
}

VideoPlayer::VideoFit VideoPlayer::fit() const
{
    return m_fit;
}

void VideoPlayer::setFit(VideoFit fit)
{
    if (fit == m_fit)
    {
        return;
    }

    m_fit = fit;
    m_settings->setVideoFit(wordOf(m_fit));
    Q_EMIT fitChanged();
}

bool VideoPlayer::startsMuted() const
{
    return m_startMuted;
}

void VideoPlayer::setStartMuted(bool muted)
{
    if (muted == m_startMuted)
    {
        return;
    }

    m_startMuted = muted;
    m_settings->setStartVideosMuted(m_startMuted);
    Q_EMIT startMutedChanged();
}

void VideoPlayer::requestStreamUrl(qint64 startPositionMs)
{
    m_waitingForSource = true;
    setSource({}, startPositionMs);
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        m_waitingForSource = false;
        setErrorMessage(cannotPlay(i18nc("@info", "not connected to the server")));
        Q_EMIT sourceChanged();
        return;
    }

    const int openCount = m_openCount;
    client->streamUrl(m_libraryVideoId)
        .then(this, [this, openCount, startPositionMs](const server_client::Result<server_client::StreamUrl>& answer) {
            if (openCount != m_openCount)
            {
                return;  // the viewer has moved on
            }

            m_waitingForSource = false;
            if (!answer.has_value())
            {
                setErrorMessage(cannotPlay(reasonOf(answer.error())));
                Q_EMIT sourceChanged();
                return;
            }

            setSource(answer->url, startPositionMs);
        });
}

void VideoPlayer::requestStoryboard()
{
    setStoryboard(std::nullopt);
    server_client::ServerClient* client = m_connection->loggedInClient();
    if (client == nullptr)
    {
        return;
    }

    const int openCount = m_openCount;
    client->storyboard(m_libraryVideoId)
        .then(this, [this, openCount](const server_client::Result<server_client::Storyboard>& answer) {
            // Without previews the scrub bar still works, so a refusal is not worth a message.
            if (openCount == m_openCount && answer.has_value())
            {
                setStoryboard(*answer);
            }
        });
}

void VideoPlayer::setStoryboard(std::optional<server_client::Storyboard> storyboard)
{
    if (!storyboard.has_value() && !m_storyboard.has_value())
    {
        return;
    }

    m_storyboard = std::move(storyboard);
    Q_EMIT previewsChanged();
}

void VideoPlayer::setSource(const QUrl& source, qint64 startPositionMs)
{
    m_source = source;
    m_startPositionMs = startPositionMs;
    Q_EMIT sourceChanged();
}

void VideoPlayer::setErrorMessage(const QString& message)
{
    if (message == m_errorMessage)
    {
        return;
    }

    m_errorMessage = message;
    Q_EMIT errorMessageChanged();
}

}  // namespace photobook::video_player
