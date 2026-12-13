#include "remindmealarmpresenter.h"

#include <QGuiApplication>
#include <QTimer>

#include <KNotification>

#include <memory>

#include "remindmealarmdialog.h"
#include "remindmealarmnotification.h"
#include "remindmereminderlistdialog.h"

namespace
{
// Upper bound on how long a headless alarm may keep the process alive. KNotifications only reports
// closed() for a notification that was actually shown and closed; a sound-only event (the shipped
// notifyrc) or a session without a notification server never does, so without this guard the fired
// alarm would stay pending and the helper could never exit.
// shortcut: fixed 10 s guard, raise it if a notification server can hold a popup longer.
constexpr int headlessAlarmAckMs = 10 * 1000;
}

AlarmPresenter::AlarmPresenter(RemindmeEngine &engine, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
{
    // A cancellation from KRunner ("rme cancel ...") acknowledges the alarm, so its window must not
    // keep ringing for a timer the engine no longer has.
    connect(&m_engine, &RemindmeEngine::timerRemoved, this, [this](qint32 id) {
        if (auto *dialog = qobject_cast<RemindmeAlarmDialog *>(m_dialogs.value(id).data())) {
            dialog->close();
        }
    });
    // The overview is a live view: a timer created, cancelled or snoozed elsewhere must show up (or
    // go) while the window stays open, instead of keeping the snapshot it was opened with.
    connect(&m_engine, &RemindmeEngine::timerCountChanged, this, [this]() {
        refreshReminders();
    });
}

void AlarmPresenter::refreshReminders()
{
    if (!m_reminders) {
        return;
    }
    const QList<Remindme::TimerInfo> timers = m_engine.list();
    // An overview whose last timer went away closes, exactly as it did when its final row was
    // cancelled; an empty window would only hold the process up.
    if (timers.isEmpty()) {
        m_reminders->close();
        return;
    }
    m_reminders->setTimers(timers);
}

void AlarmPresenter::presentExpiry(const Remindme::TimerInfo &timer)
{
    // Headless contexts (e.g. CI, no desktop) cannot show a window. An expired timer was already
    // removed by the engine, so the alarm degrades to a single sound notification.
    if (QGuiApplication::platformName() == QLatin1String("offscreen")) {
        presentSound(timer);
        return;
    }
    presentDialog(timer);
}

void AlarmPresenter::presentReminders(const QList<Remindme::TimerInfo> &timers)
{
    // A reminder for still-running timers has no headless form: there is nothing to ring.
    if (QGuiApplication::platformName() == QLatin1String("offscreen")) {
        return;
    }

    // One window lists every waiting timer; a new request replaces it so it never shows a stale set.
    auto *dialog = new ReminderListDialog(timers, [this]() {
        return m_engine.nowMs();
    });
    const QPointer<ReminderListDialog> previous = m_reminders;
    m_reminders = dialog;
    // Count before closing the previous window: its later destruction decrements the count again,
    // so the presenter never reports "nothing on screen" while this window is still open.
    ++m_openDialogCount;
    connect(dialog, &ReminderListDialog::cancelRequested, this, [this](const Remindme::TimerInfo &timer) {
        // A failed save leaves the timer in the engine, and the count-change refresh then keeps its
        // row, so there is nothing to undo here.
        m_engine.cancel(timer.id);
    });
    connect(dialog, &QObject::destroyed, this, [this]() {
        --m_openDialogCount;
        emitFinishedIfIdle();
    });
    dialog->show();
    // This process runs in the background, so the window could otherwise map behind the active
    // window (especially on Wayland).
    dialog->raise();
    dialog->activateWindow();
    if (previous) {
        previous->close();
    }
}

bool AlarmPresenter::isPresenting() const
{
    return m_openDialogCount > 0 || m_pendingSoundCount > 0;
}

void AlarmPresenter::presentDialog(const Remindme::TimerInfo &timer)
{
    // The overview lists still-active timers, so an expiry makes its rows stale; close it and let
    // the user reopen the list rather than act on a timer that already fired.
    // shortcut: the overview is not refreshed for timer changes made elsewhere, close it instead;
    // refresh it live if that becomes annoying.
    if (m_reminders) {
        m_reminders->close();
    }

    // The dialog shows the message and loops the alarm sound until the user snoozes or dismisses
    // it (see RemindmeAlarmDialog).
    auto *dialog = new RemindmeAlarmDialog(timer, m_engine.nowMs());
    const QPointer<QWidget> previous = m_dialogs.value(timer.id);
    m_dialogs.insert(timer.id, dialog);
    // Count before closing the previous window: its later destruction decrements the count again,
    // so the presenter never reports "nothing on screen" while this timer still has a window.
    ++m_openDialogCount;
    connect(dialog, &RemindmeAlarmDialog::snoozeRequested, this, [this, dialog, timer](int minutes) {
        // Close the window only once the snooze is on disk. On a failed save the alarm stays pending,
        // so the window must stay up (or the process would exit showing nothing for it).
        if (m_engine.snooze(timer, static_cast<qint64>(minutes) * Remindme::minuteMs)) {
            dialog->accept();
        } else {
            dialog->showSaveFailure();
        }
    });
    // Dismiss goes through cancel() below, whose timerRemoved() closes the window once the
    // acknowledgment is persisted; a failed save leaves it open and says why. On success that same
    // close emits rejected() again, so only the attempt that finds the timer still there reports a
    // failure.
    connect(dialog, &RemindmeAlarmDialog::dismissRequested, this, [this, timer, dialog]() {
        if (m_engine.contains(timer.id) && !m_engine.cancel(timer.id)) {
            dialog->showSaveFailure();
        }
    });
    // The window is WA_DeleteOnClose, so closing it may be the last thing holding the process up
    // (e.g. a cancel-by-dismissal leaves no timers); let the host re-check idleness. Drop the
    // tracking entry here too, or the hash grows one stale key per alarm shown. A replacement
    // window is already stored under the same id by the time the old one dies, so the entry is
    // removed only while it still points at this window: comparing the pointer works inside
    // destroyed(), where the QPointer has not been nulled yet (QWidget emits it before ~QObject).
    // The stored pointer is a QWidget, so this comparison never casts down to the dialog type while
    // that part of the object is already being torn down.
    connect(dialog, &QObject::destroyed, this, [this, id = timer.id, dialog]() {
        if (m_dialogs.value(id) == dialog) {
            m_dialogs.remove(id);
        }
        --m_openDialogCount;
        emitFinishedIfIdle();
    });
    dialog->show();
    // This process runs in the background, so the dialog could otherwise map behind the active
    // window (especially on Wayland); an alarm you cannot see defeats the purpose.
    dialog->raise();
    dialog->activateWindow();

    // A re-presented alarm for the same timer replaces its window instead of stacking a duplicate.
    // Hide it before deleting: close() would emit rejected, which dismisses the timer this window
    // presents.
    if (previous) {
        previous->hide();
        previous->deleteLater();
    }
}

void AlarmPresenter::presentSound(const Remindme::TimerInfo &timer)
{
    KNotification *sound = Remindme::makeAlarmNotification(timer.message, KNotification::CloseOnTimeout, this);
    // Count the sound before sending: sendEvent() is asynchronous, and the engine's count signal
    // that reaches the quit check runs first.
    ++m_pendingSoundCount;
    // A one-shot notification is the headless form of the alarm window, so ending it acknowledges
    // the fired alarm; otherwise the entry stays pending and replays on every activation. The
    // acknowledgement cannot rely on closed() alone (see headlessAlarmAckMs), so both paths share
    // one handler that runs exactly once.
    auto acknowledged = std::make_shared<bool>(false);
    const auto acknowledge = [this, id = timer.id, acknowledged]() {
        if (*acknowledged) {
            return;
        }
        *acknowledged = true;
        m_engine.cancel(id);
        --m_pendingSoundCount;
        emitFinishedIfIdle();
    };
    connect(sound, &KNotification::closed, this, acknowledge);
    // The presenter outlives every notification, so a closed one would otherwise stay its child
    // (and keep its message) for the rest of the process.
    connect(sound, &KNotification::closed, sound, &QObject::deleteLater);
    const QPointer<KNotification> notification(sound);
    QTimer::singleShot(headlessAlarmAckMs, this, [notification, acknowledge]() {
        acknowledge();
        if (notification) {
            notification->close();
        }
    });
    sound->sendEvent();
}

void AlarmPresenter::emitFinishedIfIdle()
{
    if (!isPresenting()) {
        Q_EMIT presentationsFinished();
    }
}
