#include "deadlinescheduler.h"
#include "qtimerdeadlinescheduler.h"
#include "timerfddeadlinescheduler.h"

#include <QDateTime>
#include <QScopedPointer>
#include <QSignalSpy>
#include <QTest>

#include <optional>

// The engine tests drive expiry through a manual scheduler; these tests cover the QTimer fallback
// (its wall-clock sweep notices a clock jump and disarming stops it waking) and the production
// timerfd scheduler (a deadline crossed while suspended fires immediately).
class DeadlineSchedulerTest : public QObject
{
    Q_OBJECT

private:
    qint64 fakeNow = 0;

private Q_SLOTS:
    void testFactoryMatchesTimerfdAvailability()
    {
        QScopedPointer<DeadlineScheduler> scheduler(createDeadlineScheduler());
        QVERIFY(scheduler);

        // Where timerfd cannot be armed the factory must hand back the QTimer fallback; an
        // unusable timerfd scheduler returned here would accept deadlines and never wake.
        TimerfdDeadlineScheduler probe;
        if (probe.isUsable()) {
            QVERIFY(dynamic_cast<TimerfdDeadlineScheduler *>(scheduler.data()));
        } else {
            QVERIFY(dynamic_cast<QTimerDeadlineScheduler *>(scheduler.data()));
        }
    }

    // The wall-clock sweep is what recovers from suspend: the single-shot timer counts monotonic
    // time and pauses with the machine. An hour of monotonic wait cannot elapse inside the test,
    // so only the 500 ms sweep can deliver this wake.
    void testSweepCatchesDeadlineCrossedWhileAsleep()
    {
        fakeNow = static_cast<qint64>(1ULL << 40U);
        QTimerDeadlineScheduler scheduler([this]() {
            return fakeNow;
        });
        QSignalSpy spy(&scheduler, &DeadlineScheduler::deadlineReached);

        scheduler.setNextDeadline(fakeNow + 60 * 60 * 1000);
        fakeNow += 2 * 60 * 60 * 1000; // the deadline is crossed, as after a resume
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);

        // The deadline is spent: the scheduler must not wake again unless re-armed.
        QTest::qWait(700);
        QCOMPARE(spy.count(), 1);
    }

    void testDisarmStopsWaking()
    {
        fakeNow = static_cast<qint64>(1ULL << 40U);
        QTimerDeadlineScheduler scheduler([this]() {
            return fakeNow;
        });
        QSignalSpy spy(&scheduler, &DeadlineScheduler::deadlineReached);

        scheduler.setNextDeadline(fakeNow + 1000);
        scheduler.setNextDeadline(std::nullopt);
        fakeNow += 60 * 1000;
        QTest::qWait(700); // longer than one sweep interval
        QCOMPARE(spy.count(), 0);
    }

    // The production scheduler must be disarmed too, not only the fallback: a timer left armed
    // after the last timer was cancelled would keep waking the engine for a deadline that is gone.
    void testTimerfdDisarmStopsWaking()
    {
        TimerfdDeadlineScheduler scheduler;
        if (!scheduler.isUsable()) {
            QSKIP("timerfd is unavailable in this environment");
        }
        QSignalSpy spy(&scheduler, &DeadlineScheduler::deadlineReached);

        // Arm a deadline that would arrive inside the wait below, then disarm. The window between
        // the two calls is microseconds; the wait must outlast the armed deadline.
        scheduler.setNextDeadline(QDateTime::currentMSecsSinceEpoch() + 1000);
        scheduler.setNextDeadline(std::nullopt);
        QTest::qWait(1500);
        QCOMPARE(spy.count(), 0);
    }

    // The production scheduler: an absolute deadline already crossed (e.g. while the machine was
    // suspended) must fire immediately. That is what CLOCK_REALTIME plus TFD_TIMER_ABSTIME buys; a
    // relative wait would instead count down from resume and fire late.
    void testTimerfdFiresForPastDeadline()
    {
        TimerfdDeadlineScheduler scheduler;
        if (!scheduler.isUsable()) {
            QSKIP("timerfd is unavailable in this environment");
        }
        QSignalSpy spy(&scheduler, &DeadlineScheduler::deadlineReached);

        scheduler.setNextDeadline(QDateTime::currentMSecsSinceEpoch() - 1000);

        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);
    }
};

QTEST_GUILESS_MAIN(DeadlineSchedulerTest)

#include "deadlineschedulertest.moc"
