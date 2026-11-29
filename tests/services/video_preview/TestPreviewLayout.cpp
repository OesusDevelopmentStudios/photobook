/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <algorithm>
#include <numeric>

#include <QTest>

#include "hlp/PreviewLayout.hpp"

namespace photobook::video_preview
{

// As the server lays out a storyboard, so a video's previews are the same on this computer as in the library
class TestPreviewLayout : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void placesFramesASecondApartOrAHundredInAll_data();
    void placesFramesASecondApartOrAHundredInAll();
    void sizesFramesAsTheServerDoes_data();
    void sizesFramesAsTheServerDoes();
    void fillsTheMiddleFirstThenTheHalves();
    void fillsEveryFrameOnce_data();
    void fillsEveryFrameOnce();
};

void TestPreviewLayout::placesFramesASecondApartOrAHundredInAll_data()
{
    QTest::addColumn<qint64>("durationMs");
    QTest::addColumn<qint64>("intervalMs");
    QTest::addColumn<int>("frameCount");
    QTest::newRow("shorter than a second") << Q_INT64_C(400) << Q_INT64_C(1000) << 1;
    QTest::newRow("a minute") << Q_INT64_C(60000) << Q_INT64_C(1000) << 60;
    QTest::newRow("a minute and a bit") << Q_INT64_C(60500) << Q_INT64_C(1000) << 61;
    QTest::newRow("an hour") << Q_INT64_C(3600000) << Q_INT64_C(36000) << 100;
    QTest::newRow("unknown") << Q_INT64_C(0) << Q_INT64_C(0) << 0;
}

void TestPreviewLayout::placesFramesASecondApartOrAHundredInAll()
{
    QFETCH(qint64, durationMs);
    QFETCH(qint64, intervalMs);
    QFETCH(int, frameCount);

    const PreviewLayout layout = previewLayout(durationMs);

    QCOMPARE(layout.intervalMs, intervalMs);
    QCOMPARE(layout.frameCount, frameCount);
}

void TestPreviewLayout::sizesFramesAsTheServerDoes_data()
{
    QTest::addColumn<QSize>("videoFrame");
    QTest::addColumn<QSize>("expected");
    QTest::newRow("landscape") << QSize(1920, 1080) << QSize(160, 90);
    QTest::newRow("portrait") << QSize(1080, 1920) << QSize(160, 284);
    QTest::newRow("small") << QSize(64, 48) << QSize(64, 48);
    QTest::newRow("very tall") << QSize(100, 1000) << QSize(32, 320);
    QTest::newRow("none") << QSize() << QSize();
}

void TestPreviewLayout::sizesFramesAsTheServerDoes()
{
    QFETCH(QSize, videoFrame);
    QFETCH(QSize, expected);

    QCOMPARE(previewFrameSize(videoFrame), expected);
}

void TestPreviewLayout::fillsTheMiddleFirstThenTheHalves()
{
    QCOMPARE(fillOrder(7), QList<int>({3, 1, 5, 0, 2, 4, 6}));
    QCOMPARE(fillOrder(100).mid(0, 3), QList<int>({50, 25, 75}));
}

void TestPreviewLayout::fillsEveryFrameOnce_data()
{
    QTest::addColumn<int>("frameCount");
    for (const int count : {0, 1, 2, 3, 10, 61, 100})
    {
        QTest::addRow("%d", count) << count;
    }
}

void TestPreviewLayout::fillsEveryFrameOnce()
{
    QFETCH(int, frameCount);

    QList<int> order = fillOrder(frameCount);

    std::ranges::sort(order);
    QList<int> every(frameCount);
    std::iota(every.begin(), every.end(), 0);
    QCOMPARE(order, every);
}

}  // namespace photobook::video_preview

QTEST_GUILESS_MAIN(photobook::video_preview::TestPreviewLayout)
#include "TestPreviewLayout.moc"
