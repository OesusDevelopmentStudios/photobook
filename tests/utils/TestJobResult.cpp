/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 OesusDevelopmentStudios
 */

#include <KJob>
#include <QPointer>
#include <QTest>

#include "utils/JobResult.hpp"

namespace photobook::utils
{

namespace
{

// Ends when told to, then deletes itself, as KIO's jobs do
class FakeJob : public KJob
{
public:
    void start() override {}

    void end(int error, const QString& reason)
    {
        setError(error);
        setErrorText(reason);
        emitResult();
    }
};

}  // namespace

class TestJobResult : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void waitsForTheJob();
    void saysWhyTheJobFailed();
};

void TestJobResult::waitsForTheJob()
{
    const QPointer<FakeJob> job = new FakeJob;
    const QFuture<std::expected<void, QString>> result = resultOf(job);
    QVERIFY(!result.isFinished());

    job->end(KJob::NoError, {});

    QVERIFY(result.isFinished());
    QVERIFY(result.result().has_value());
    QTRY_VERIFY(job.isNull());
}

void TestJobResult::saysWhyTheJobFailed()
{
    auto* job = new FakeJob;
    const QFuture<std::expected<void, QString>> result = resultOf(job);

    job->end(KJob::UserDefinedError, QStringLiteral("The disk is full"));

    QVERIFY(result.isFinished());
    QCOMPARE(result.result().error_or({}), QStringLiteral("The disk is full"));
}

}  // namespace photobook::utils

QTEST_GUILESS_MAIN(photobook::utils::TestJobResult)

#include "TestJobResult.moc"
