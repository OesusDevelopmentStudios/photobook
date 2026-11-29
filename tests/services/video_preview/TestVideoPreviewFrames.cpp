/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>

#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include "VideoPreview.hpp"
#include "VideoPreviewFactory.hpp"

namespace photobook::video_preview
{

namespace
{

constexpr int timeoutMs = 30000;

bool isMostlyRed(const QColor& colour)
{
    return colour.red() > 150 && colour.blue() < 100;
}

bool isMostlyBlue(const QColor& colour)
{
    return colour.blue() > 150 && colour.red() < 100;
}

}  // namespace

// Frames of real videos, made with FFmpeg here, through Qt Multimedia's player
class TestVideoPreviewFrames : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();

    void makesEveryFrameAtItsTime();
    void turnsTheFramesAsThePlayerDoes();

private:
    // Runs FFmpeg with these arguments, then the output file's name in the test folder
    QString ffmpeg(const QStringList& arguments, const QString& fileName);

    QString m_ffmpeg;
    QTemporaryDir m_folder;
    std::unique_ptr<VideoPreview> m_preview;
};

void TestVideoPreviewFrames::initTestCase()
{
    m_ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    if (m_ffmpeg.isEmpty())
    {
        QSKIP("FFmpeg makes the test videos");
    }

    QVERIFY(m_folder.isValid());
}

void TestVideoPreviewFrames::init()
{
    m_preview = createVideoPreview();
}

QString TestVideoPreviewFrames::ffmpeg(const QStringList& arguments, const QString& fileName)
{
    const QString filePath = m_folder.filePath(fileName);
    QProcess process;
    process.start(m_ffmpeg,
                  QStringList{QStringLiteral("-loglevel"), QStringLiteral("error"), QStringLiteral("-y")} + arguments +
                      QStringList{filePath});
    const bool made =
        process.waitForFinished(timeoutMs) && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    if (!made)
    {
        qWarning("FFmpeg: %s", process.readAllStandardError().constData());
    }

    return made ? filePath : QString();
}

// Twelve seconds: red for six, then blue. MPEG-4 Part 2, which every FFmpeg build writes and reads.
void TestVideoPreviewFrames::makesEveryFrameAtItsTime()
{
    const QString video = ffmpeg({QStringLiteral("-f"),
                                  QStringLiteral("lavfi"),
                                  QStringLiteral("-i"),
                                  QStringLiteral("color=c=red:s=320x180:r=10:d=6"),
                                  QStringLiteral("-f"),
                                  QStringLiteral("lavfi"),
                                  QStringLiteral("-i"),
                                  QStringLiteral("color=c=blue:s=320x180:r=10:d=6"),
                                  QStringLiteral("-filter_complex"),
                                  QStringLiteral("[0][1]concat=n=2:v=1"),
                                  QStringLiteral("-c:v"),
                                  QStringLiteral("mpeg4")},
                                 QStringLiteral("colours.mp4"));
    QVERIFY(!video.isEmpty());

    m_preview->open(video);

    QTRY_COMPARE_WITH_TIMEOUT(m_preview->madeCount(), 12, timeoutMs);
    QCOMPARE(m_preview->frameCount(), 12);
    QCOMPARE(m_preview->frameSize(), QSize(160, 90));
    for (int second = 0; second < 12; ++second)
    {
        const QColor colour = m_preview->frameNear(second * 1000).pixelColor(80, 45);
        QVERIFY2(second < 6 ? isMostlyRed(colour) : isMostlyBlue(colour),
                 qPrintable(QStringLiteral("%1 s: %2").arg(second).arg(colour.name())));
    }
}

// As phones store portrait videos: landscape pixels and a rotation to show them with
void TestVideoPreviewFrames::turnsTheFramesAsThePlayerDoes()
{
    const QString landscape = ffmpeg({QStringLiteral("-f"),
                                      QStringLiteral("lavfi"),
                                      QStringLiteral("-i"),
                                      QStringLiteral("testsrc=s=320x180:r=10:d=2"),
                                      QStringLiteral("-c:v"),
                                      QStringLiteral("mpeg4")},
                                     QStringLiteral("landscape.mp4"));
    QVERIFY(!landscape.isEmpty());
    const QString portrait = ffmpeg({QStringLiteral("-display_rotation"),
                                     QStringLiteral("90"),
                                     QStringLiteral("-i"),
                                     landscape,
                                     QStringLiteral("-c"),
                                     QStringLiteral("copy")},
                                    QStringLiteral("portrait.mp4"));
    QVERIFY(!portrait.isEmpty());

    m_preview->open(portrait);

    QTRY_COMPARE_WITH_TIMEOUT(m_preview->madeCount(), 2, timeoutMs);
    QCOMPARE(m_preview->frameSize(), QSize(160, 284));
}

}  // namespace photobook::video_preview

QTEST_GUILESS_MAIN(photobook::video_preview::TestVideoPreviewFrames)
#include "TestVideoPreviewFrames.moc"
