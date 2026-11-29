/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <memory>
#include <optional>

#include <QSignalSpy>
#include <QTest>

#include "FrameGrabber.hpp"
#include "VideoPreview.hpp"

namespace photobook::video_preview
{

namespace
{

// Answers only when the test says so; remembers what it was asked.
class FakeGrabber : public FrameGrabber
{
    Q_OBJECT

public:
    void open(const QString& filePath) override
    {
        openedFiles.append(filePath);
        isOpen = true;
        wanted.reset();
    }

    void close() override
    {
        isOpen = false;
        wanted.reset();
    }

    void grab(qint64 positionMs) override
    {
        grabbedTimes.append(positionMs);
        wanted = positionMs;
    }

    void answerOpened(qint64 durationMs)
    {
        Q_EMIT opened(durationMs);
    }

    // A frame of that colour, 1280 × 720 as a video shows it; a null one if not valid
    void answerFrame(const QColor& colour = Qt::darkCyan)
    {
        QImage frame;
        if (colour.isValid())
        {
            frame = QImage(1280, 720, QImage::Format_RGB32);
            frame.fill(colour);
        }

        const qint64 positionMs = wanted.value_or(-1);
        wanted.reset();
        Q_EMIT grabbed(positionMs, frame);
    }

    void answerFailed()
    {
        isOpen = false;
        Q_EMIT failed();
    }

    QStringList openedFiles;
    QList<qint64> grabbedTimes;
    std::optional<qint64> wanted;
    bool isOpen = false;
};

const QString beachVideo = QStringLiteral("/videos/beach.mp4");
const QString harbourVideo = QStringLiteral("/videos/harbour.mp4");
const QString tideVideo = QStringLiteral("/videos/tide.mp4");

}  // namespace

class TestVideoPreview : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void hasNoFramesAtFirst();
    void asksForTheFramesInTheFillOrder();
    void givesTheNearestFrameMadeSoFar();
    void makesFramesTheSizeTheServerWould();
    void letsGoOfTheFileWhenAllAreMade();
    void leavesOutAFrameThatDidNotCome();
    void stopsTheWorkWhenClosed();
    void goesOnWhereItStoppedWhenOpenedAgain();
    void ignoresAFrameOfTheVideoBefore();
    void keepsThePreviousVideosFrames();
    void forgetsTheVideoBeforeThePreviousOne();
    void hasNoFramesForAVideoThatCannotPlay();

private:
    // Opened, with the length known, so the first frame is asked for
    void openTenSecondVideo(const QString& filePath = beachVideo);

    FakeGrabber* m_grabber = nullptr;  // owned by m_preview
    std::unique_ptr<VideoPreview> m_preview;
};

void TestVideoPreview::init()
{
    auto grabber = std::make_unique<FakeGrabber>();
    m_grabber = grabber.get();
    m_preview = std::make_unique<VideoPreview>(std::move(grabber));
}

void TestVideoPreview::openTenSecondVideo(const QString& filePath)
{
    m_preview->open(filePath);
    m_grabber->answerOpened(10000);
}

void TestVideoPreview::hasNoFramesAtFirst()
{
    QCOMPARE(m_preview->frameCount(), 0);
    QVERIFY(m_preview->frameNear(0).isNull());

    m_preview->open(beachVideo);

    QCOMPARE(m_grabber->openedFiles, QStringList{beachVideo});
    QCOMPARE(m_preview->filePath(), beachVideo);
    QCOMPARE(m_preview->frameCount(), 0);  // until the length is known
    QVERIFY(m_preview->frameNear(0).isNull());
}

// One at a time: the next after the frame before has come
void TestVideoPreview::asksForTheFramesInTheFillOrder()
{
    openTenSecondVideo();
    QCOMPARE(m_preview->frameCount(), 10);
    QCOMPARE(m_preview->intervalMs(), Q_INT64_C(1000));
    QCOMPARE(m_grabber->grabbedTimes, QList<qint64>{5000});

    m_grabber->answerFrame();
    m_grabber->answerFrame();
    m_grabber->answerFrame();

    QCOMPARE(m_grabber->grabbedTimes, QList<qint64>({5000, 2000, 8000, 1000}));
    QCOMPARE(m_preview->madeCount(), 3);
}

void TestVideoPreview::givesTheNearestFrameMadeSoFar()
{
    openTenSecondVideo();
    QSignalSpy changes(m_preview.get(), &VideoPreview::framesChanged);
    m_grabber->answerFrame(Qt::red);    // at 5 s
    m_grabber->answerFrame(Qt::green);  // at 2 s
    QCOMPARE(changes.count(), 2);

    QCOMPARE(m_preview->frameNear(0).pixelColor(0, 0), QColor(Qt::green));
    QCOMPARE(m_preview->frameNear(3400).pixelColor(0, 0), QColor(Qt::green));
    QCOMPARE(m_preview->frameNear(3600).pixelColor(0, 0), QColor(Qt::red));
    QCOMPARE(m_preview->frameNear(60000).pixelColor(0, 0), QColor(Qt::red));  // past the end: the last one
}

void TestVideoPreview::makesFramesTheSizeTheServerWould()
{
    openTenSecondVideo();

    m_grabber->answerFrame();

    QCOMPARE(m_preview->frameSize(), QSize(160, 90));
    QCOMPARE(m_preview->frameNear(5000).size(), QSize(160, 90));
}

void TestVideoPreview::letsGoOfTheFileWhenAllAreMade()
{
    openTenSecondVideo();

    for (int frame = 0; frame < 10; ++frame)
    {
        QVERIFY(m_grabber->isOpen);
        m_grabber->answerFrame();
    }

    QCOMPARE(m_preview->madeCount(), 10);
    QCOMPARE(m_grabber->grabbedTimes.size(), 10);
    QVERIFY(!m_grabber->isOpen);
    m_preview->open(beachVideo);  // nothing left to do
    QCOMPARE(m_grabber->openedFiles.size(), 1);
}

void TestVideoPreview::leavesOutAFrameThatDidNotCome()
{
    openTenSecondVideo();

    m_grabber->answerFrame(QColor());  // at 5 s: none
    m_grabber->answerFrame(Qt::green);

    QCOMPARE(m_grabber->grabbedTimes, QList<qint64>({5000, 2000, 8000}));
    QCOMPARE(m_preview->madeCount(), 1);
    QCOMPARE(m_preview->frameNear(5000).pixelColor(0, 0), QColor(Qt::green));
}

void TestVideoPreview::stopsTheWorkWhenClosed()
{
    openTenSecondVideo();
    m_grabber->answerFrame();

    m_preview->close();

    QVERIFY(!m_grabber->isOpen);
    QCOMPARE(m_grabber->grabbedTimes.size(), 2);
    QCOMPARE(m_preview->madeCount(), 1);  // kept
}

void TestVideoPreview::goesOnWhereItStoppedWhenOpenedAgain()
{
    openTenSecondVideo();
    m_grabber->answerFrame();
    m_preview->close();  // e.g. a photo on screen; the frame at 2 s was asked for, not made

    openTenSecondVideo();

    QCOMPARE(m_grabber->openedFiles, QStringList({beachVideo, beachVideo}));
    QCOMPARE(m_grabber->grabbedTimes, QList<qint64>({5000, 2000, 2000}));
    m_grabber->answerFrame();
    QCOMPARE(m_grabber->grabbedTimes.last(), Q_INT64_C(8000));
    QCOMPARE(m_preview->madeCount(), 2);
}

// An answer still on its way when another video opened
void TestVideoPreview::ignoresAFrameOfTheVideoBefore()
{
    openTenSecondVideo();
    m_preview->open(harbourVideo);

    m_grabber->answerFrame();

    QCOMPARE(m_preview->filePath(), harbourVideo);
    QCOMPARE(m_preview->madeCount(), 0);
}

void TestVideoPreview::keepsThePreviousVideosFrames()
{
    openTenSecondVideo(beachVideo);
    m_grabber->answerFrame(Qt::red);
    openTenSecondVideo(harbourVideo);
    m_grabber->answerFrame(Qt::green);

    m_preview->open(beachVideo);  // back

    QCOMPARE(m_preview->filePath(), beachVideo);
    QCOMPARE(m_preview->madeCount(), 1);
    QCOMPARE(m_preview->frameNear(5000).pixelColor(0, 0), QColor(Qt::red));
    m_preview->open(harbourVideo);  // and forth
    QCOMPARE(m_preview->frameNear(5000).pixelColor(0, 0), QColor(Qt::green));
}

void TestVideoPreview::forgetsTheVideoBeforeThePreviousOne()
{
    openTenSecondVideo(beachVideo);
    m_grabber->answerFrame();
    openTenSecondVideo(harbourVideo);
    openTenSecondVideo(tideVideo);

    m_preview->open(beachVideo);

    QCOMPARE(m_preview->frameCount(), 0);  // starts over
    QCOMPARE(m_preview->madeCount(), 0);
}

void TestVideoPreview::hasNoFramesForAVideoThatCannotPlay()
{
    m_preview->open(beachVideo);

    m_grabber->answerFailed();

    QCOMPARE(m_preview->frameCount(), 0);
    QVERIFY(m_preview->frameNear(0).isNull());
    QVERIFY(m_grabber->grabbedTimes.isEmpty());
}

}  // namespace photobook::video_preview

QTEST_GUILESS_MAIN(photobook::video_preview::TestVideoPreview)
#include "TestVideoPreview.moc"
