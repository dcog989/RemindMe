#include "remindmealarmpresenter.h"
#include "remindmealarmdialog.h"
#include "remindmealarmnotification.h"
#include "remindmeengine.h"
#include "remindmereminderlistdialog.h"
#include "remindmetime.h"
#include "testdeadlinescheduler.h"

#include <KConfig>

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QList>
#include <QPushButton>
#include <QScreen>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QWidget>

#include <memory>

using namespace Remindme;

// The presenter decides the process's right to exit from its open-window and in-flight-sound
// counts: a wrong count either drops a live alarm or keeps the process alive forever. This drives
// the windowed path (the sound path needs a notification service), so the test runs on a platform
// that can create widgets without a display (see QT_QPA_PLATFORM in autotests/CMakeLists.txt).
class RemindmeAlarmPresenterTest : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> tempDir;
    // Pinned so the overdue line ("due N minutes ago") is deterministic; the scheduler must
    // outlive the engine it is injected into.
    qint64 fakeNowMs = 0;
    std::unique_ptr<TestDeadlineScheduler> scheduler;
    std::unique_ptr<RemindmeEngine> engine;
    std::unique_ptr<AlarmPresenter> presenter;

    template<typename T>
    static QList<T *> visibleDialogs()
    {
        QList<T *> dialogs;
        for (QWidget *widget : QApplication::topLevelWidgets()) {
            auto *dialog = qobject_cast<T *>(widget);
            if (dialog && dialog->isVisible()) {
                dialogs.append(dialog);
            }
        }
        return dialogs;
    }

    static TimerInfo timer(int id, const QString &message)
    {
        return TimerInfo{.id = id, .deadline = 0, .message = message};
    }

    QString stateFilePath() const
    {
        return tempDir->filePath(QStringLiteral("timers.json"));
    }

    // Makes the next save fail: QSaveFile::commit() renames its temporary file over the state path,
    // and that fails when the path is a directory (also as root, unlike a read-only directory).
    bool makeStateFileUnwritable()
    {
        return QFile::remove(stateFilePath()) && QDir().mkpath(stateFilePath());
    }

    static bool mentionsSaveFailure(const QWidget *dialog)
    {
        for (const QLabel *label : dialog->findChildren<QLabel *>()) {
            if (label->text().contains(QStringLiteral("Could not save"))) {
                return true;
            }
        }
        return false;
    }

    static void clickButton(QWidget *window, const QString &text)
    {
        for (QPushButton *button : window->findChildren<QPushButton *>()) {
            if (button->text() == text) {
                button->click();
                return;
            }
        }
    }

    static bool mentionsOverdue(const QWidget *dialog)
    {
        for (const QLabel *label : dialog->findChildren<QLabel *>()) {
            if (label->text().contains(QStringLiteral("overdue"))) {
                return true;
            }
        }
        return false;
    }

private Q_SLOTS:
    void init()
    {
        tempDir = std::make_unique<QTemporaryDir>();
        QVERIFY(tempDir->isValid());
        scheduler = std::make_unique<TestDeadlineScheduler>([this]() {
            return fakeNowMs;
        });
        engine = std::make_unique<RemindmeEngine>(nullptr, stateFilePath(), scheduler.get());
        presenter = std::make_unique<AlarmPresenter>(*engine);
    }

    void testWindowLifetimeDrivesIdleState()
    {
        QSignalSpy finishedSpy(presenter.get(), &AlarmPresenter::presentationsFinished);

        QVERIFY(!presenter->isPresenting());

        presenter->presentExpiry(timer(1, QStringLiteral("tea")));
        QVERIFY(presenter->isPresenting());
        QCOMPARE(finishedSpy.count(), 0); // not idle while the window is open

        delete visibleDialogs<RemindmeAlarmDialog>().constFirst();

        // The host may exit again once the window is gone, and is told exactly once.
        QVERIFY(!presenter->isPresenting());
        QCOMPARE(finishedSpy.count(), 1);
    }

    void testFinishOnlyAfterTheLastWindowCloses()
    {
        QSignalSpy finishedSpy(presenter.get(), &AlarmPresenter::presentationsFinished);

        presenter->presentExpiry(timer(1, QStringLiteral("one")));
        presenter->presentExpiry(timer(2, QStringLiteral("two")));
        const QList<RemindmeAlarmDialog *> dialogs = visibleDialogs<RemindmeAlarmDialog>();
        QCOMPARE(dialogs.size(), 2);

        delete dialogs.at(0);
        QVERIFY(presenter->isPresenting()); // one window still open
        QCOMPARE(finishedSpy.count(), 0);

        delete dialogs.at(1);
        QVERIFY(!presenter->isPresenting());
        QCOMPARE(finishedSpy.count(), 1);
    }

    void testReminderOverviewShowsEveryTimer()
    {
        // Real engine entries: the Cancel button must drop the timer, not only its row.
        const auto one = engine->create(10 * 60, QStringLiteral("one"));
        const auto two = engine->create(20 * 60, QStringLiteral("two"));
        const auto three = engine->create(30 * 60, QStringLiteral("three"));
        QVERIFY(one.has_value());
        QVERIFY(two.has_value());
        QVERIFY(three.has_value());
        presenter->presentReminders({*one, *two, *three});

        // One window for the whole set, with one cancel button per timer.
        const QList<ReminderListDialog *> dialogs = visibleDialogs<ReminderListDialog>();
        QCOMPARE(dialogs.size(), 1);
        ReminderListDialog *dialog = dialogs.constFirst();
        QCOMPARE(dialog->findChildren<QPushButton *>().size(), 3);
        // The height is fixed to the rows, so it can never be dragged into KWin's 150 px floor.
        QCOMPARE(dialog->minimumHeight(), dialog->maximumHeight());
        QCOMPARE(dialog->height(), dialog->minimumHeight());

        // Acting on a timer drops its row and cancels the timer; the overview stays open for the rest.
        for (QPushButton *button : dialog->findChildren<QPushButton *>()) {
            if (button->text() == QStringLiteral("Cancel timer")) {
                button->click();
                break;
            }
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCOMPARE(dialog->findChildren<QPushButton *>().size(), 2);
        QVERIFY(presenter->isPresenting());
        QVERIFY(!engine->contains(one->id));
        QCOMPARE(engine->list().size(), 2);
    }

    void testReminderOverviewTracksNewTimers()
    {
        const auto first = engine->create(10 * 60, QStringLiteral("first"));
        QVERIFY(first.has_value());
        presenter->presentReminders({*first});
        ReminderListDialog *dialog = visibleDialogs<ReminderListDialog>().constFirst();
        QCOMPARE(dialog->findChildren<QPushButton *>().size(), 1);

        // A timer created from KRunner while the window is open must appear in it, in place rather
        // than as a second window.
        const auto second = engine->create(20 * 60, QStringLiteral("second"));
        QVERIFY(second.has_value());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCOMPARE(visibleDialogs<ReminderListDialog>().size(), 1);
        QCOMPARE(dialog->findChildren<QPushButton *>().size(), 2);
    }

    void testReminderOverviewListsTheSoonestFirst()
    {
        // Created longest-first on purpose: the set arrives id-ordered, and the window must still
        // put the next deadline at the top.
        const auto later = engine->create(20 * 60, QStringLiteral("later"));
        const auto sooner = engine->create(10 * 60, QStringLiteral("sooner"));
        QVERIFY(later.has_value());
        QVERIFY(sooner.has_value());
        presenter->presentReminders(engine->list());

        QList<QString> dueLines;
        for (const QLabel *label : visibleDialogs<ReminderListDialog>().constFirst()->findChildren<QLabel *>()) {
            if (label->text().startsWith(QStringLiteral("Due "))) {
                dueLines.append(label->text());
            }
        }
        QCOMPARE(dueLines.size(), 2);
        QCOMPARE(dueLines.constFirst(), QStringLiteral("Due %1.").arg(Remindme::formatReminderTime(QDateTime::fromMSecsSinceEpoch(sooner->deadline), false)));
    }

    void testReminderOverviewClosesWithTheLastRow()
    {
        const auto only = engine->create(10 * 60, QStringLiteral("only"));
        QVERIFY(only.has_value());
        presenter->presentReminders({*only});
        QCOMPARE(visibleDialogs<ReminderListDialog>().size(), 1);

        clickButton(visibleDialogs<ReminderListDialog>().constFirst(), QStringLiteral("Cancel timer"));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

        // With the last row gone the window closes, so an empty overview cannot keep the process up.
        QVERIFY(visibleDialogs<ReminderListDialog>().isEmpty());
        QVERIFY(engine->isEmpty());
        QVERIFY(!presenter->isPresenting());
    }

    void testCancelFromTheEngineClosesTheAlarmWindow()
    {
        QVERIFY(engine->create(60, QStringLiteral("tea")).has_value());
        presenter->presentExpiry(timer(1, QStringLiteral("tea")));
        QCOMPARE(visibleDialogs<RemindmeAlarmDialog>().size(), 1);

        // "rme cancel 1": the engine drops the entry, so the window must go with it.
        QVERIFY(engine->cancel(1));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCOMPARE(visibleDialogs<RemindmeAlarmDialog>().size(), 0);
        QVERIFY(!presenter->isPresenting());
        QVERIFY(!engine->contains(1));
    }

    void testReplacingAnAlarmKeepsItsTimer()
    {
        QVERIFY(engine->create(60, QStringLiteral("tea")).has_value());
        presenter->presentExpiry(timer(1, QStringLiteral("tea")));
        presenter->presentExpiry(timer(1, QStringLiteral("tea")));

        // Replacing the window must not dismiss the timer it presents.
        QVERIFY(engine->contains(1));
        QCOMPARE(visibleDialogs<RemindmeAlarmDialog>().size(), 1);
    }

    void testReminderOverviewWidthIsCapped()
    {
        // The window is fixed-size, so a long message must not widen it past the screen.
        presenter->presentReminders({timer(1, QString(500, QLatin1Char('x')))});

        const QList<ReminderListDialog *> dialogs = visibleDialogs<ReminderListDialog>();
        QCOMPARE(dialogs.size(), 1);
        QVERIFY(dialogs.constFirst()->width() <= Remindme::dialogMaxWidth);
    }

    void testReminderOverviewReportsNoTimers()
    {
        // "rme list" with nothing active still opens the overview, which says so.
        presenter->presentReminders({});
        const QList<ReminderListDialog *> dialogs = visibleDialogs<ReminderListDialog>();
        QCOMPARE(dialogs.size(), 1);
        bool sawEmptyText = false;
        for (const QLabel *label : dialogs.constFirst()->findChildren<QLabel *>()) {
            sawEmptyText = sawEmptyText || label->text() == QStringLiteral("No active timers.");
        }
        QVERIFY(sawEmptyText);
        QVERIFY(presenter->isPresenting());
    }

    void testLongMessageStaysOnScreen()
    {
        presenter->presentExpiry(timer(1, QStringLiteral("word ").repeated(2000)));

        // The text column scrolls once it would exceed a third of the screen, so a long message
        // can never make the fixed-size window taller than the display.
        const QList<RemindmeAlarmDialog *> dialogs = visibleDialogs<RemindmeAlarmDialog>();
        QCOMPARE(dialogs.size(), 1);
        QVERIFY(dialogs.constFirst()->height() <= QGuiApplication::primaryScreen()->availableGeometry().height());
    }

    void testLongUnbrokenMessageIsCapped()
    {
        // A single token cannot wrap: the fixed width must still cap it (the tooltip carries the
        // full text).
        presenter->presentExpiry(timer(1, QString(2000, QLatin1Char('x'))));

        const QList<RemindmeAlarmDialog *> dialogs = visibleDialogs<RemindmeAlarmDialog>();
        QCOMPARE(dialogs.size(), 1);
        QVERIFY(dialogs.constFirst()->width() <= Remindme::dialogMaxWidth);
        QVERIFY(dialogs.constFirst()->height() <= QGuiApplication::primaryScreen()->availableGeometry().height());
    }

    void testLateAlarmShowsTheOverdueLine()
    {
        // An alarm that surfaces well after its deadline says when it was due, so a warning missed
        // during a suspend is not mistaken for one that fired on time.
        presenter->presentExpiry(TimerInfo{.id = 1, .deadline = fakeNowMs - 2 * 60 * 1000, .message = QStringLiteral("tea")});
        QVERIFY(mentionsOverdue(visibleDialogs<RemindmeAlarmDialog>().constFirst()));
    }

    void testTimelyAlarmHasNoOverdueLine()
    {
        // Ordinary scheduling jitter must not read as a missed alarm.
        presenter->presentExpiry(TimerInfo{.id = 1, .deadline = fakeNowMs - 30 * 1000, .message = QStringLiteral("tea")});
        QVERIFY(!mentionsOverdue(visibleDialogs<RemindmeAlarmDialog>().constFirst()));
    }

    void testDismissButtonAcknowledgesTheAlarm()
    {
        const auto created = engine->create(60, QStringLiteral("tea"));
        QVERIFY(created.has_value());
        presenter->presentExpiry(*created);

        clickButton(visibleDialogs<RemindmeAlarmDialog>().constFirst(), QStringLiteral("Dismiss"));

        // Dismiss is an acknowledgement: the entry leaves the engine, so it is not replayed.
        QVERIFY(!engine->contains(created->id));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!presenter->isPresenting());
    }

    void testClosingTheAlarmAcknowledgesIt()
    {
        const auto created = engine->create(60, QStringLiteral("tea"));
        QVERIFY(created.has_value());
        presenter->presentExpiry(*created);

        // X or Esc closes the window; the alarm must not stay pending behind it.
        visibleDialogs<RemindmeAlarmDialog>().constFirst()->reject();

        QVERIFY(!engine->contains(created->id));
    }

    void testSnoozeKeepsTheTimer()
    {
        const auto created = engine->create(60, QStringLiteral("tea"));
        QVERIFY(created.has_value());
        presenter->presentExpiry(*created);

        clickButton(visibleDialogs<RemindmeAlarmDialog>().constFirst(), QStringLiteral("Snooze"));

        const QList<TimerInfo> timers = engine->list();
        QCOMPARE(timers.size(), 1);
        QVERIFY(timers.constFirst().deadline > created->deadline);
    }

    void testSnoozeFailureKeepsTheWindowOpen()
    {
        const auto created = engine->create(60, QStringLiteral("tea"));
        QVERIFY(created.has_value());
        presenter->presentExpiry(*created);
        QVERIFY(makeStateFileUnwritable());

        clickButton(visibleDialogs<RemindmeAlarmDialog>().constFirst(), QStringLiteral("Snooze"));

        // An unsaved snooze must not close the window: the alarm would be gone from screen while the
        // entry is still pending, and the process would be free to exit.
        QCOMPARE(visibleDialogs<RemindmeAlarmDialog>().size(), 1);
        QVERIFY(mentionsSaveFailure(visibleDialogs<RemindmeAlarmDialog>().constFirst()));
        QVERIFY(engine->contains(created->id));
        QVERIFY(presenter->isPresenting());
    }

    void testDismissFailureKeepsTheWindowOpen()
    {
        const auto created = engine->create(60, QStringLiteral("tea"));
        QVERIFY(created.has_value());
        presenter->presentExpiry(*created);
        QVERIFY(makeStateFileUnwritable());

        clickButton(visibleDialogs<RemindmeAlarmDialog>().constFirst(), QStringLiteral("Dismiss"));

        QCOMPARE(visibleDialogs<RemindmeAlarmDialog>().size(), 1);
        QVERIFY(mentionsSaveFailure(visibleDialogs<RemindmeAlarmDialog>().constFirst()));
        QVERIFY(engine->contains(created->id));
        QVERIFY(presenter->isPresenting());
    }

    void testNotifyrcDefinesTheAlarmEvent()
    {
        // The event ids live in the code and in the installed notifyrc. A rename in one of them
        // makes KNotification fall back to an event with no configured sound.
        KConfig notifyrc(QStringLiteral(REMINDME_NOTIFYRC_PATH), KConfig::SimpleConfig);
        for (const char *eventId : {Remindme::alarmEventId, Remindme::autostartEventId}) {
            QVERIFY(notifyrc.hasGroup(QStringLiteral("Event/%1").arg(QString::fromLatin1(eventId))));
        }
    }

    // A failed assertion would otherwise leave a window behind for the next test to find.
    void cleanup()
    {
        for (ReminderListDialog *dialog : visibleDialogs<ReminderListDialog>()) {
            delete dialog;
        }
        for (RemindmeAlarmDialog *dialog : visibleDialogs<RemindmeAlarmDialog>()) {
            delete dialog;
        }
        presenter.reset();
        engine.reset();
        scheduler.reset();
        tempDir.reset();
    }
};

QTEST_MAIN(RemindmeAlarmPresenterTest)

#include "remindmealarmpresentertest.moc"
