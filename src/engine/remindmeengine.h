#pragma once

#include <QList>
#include <QMap>
#include <QObject>
#include <QString>

#include <optional>

#include "timerinfo.h"

namespace Remindme
{
// Milliseconds in a minute: the snooze spinner counts minutes and the engine stores milliseconds,
// so both convert through this instead of repeating the factor.
constexpr qint64 minuteMs = 60 * 1000;

// How long a snooze extends a timer by; the alarm dialog derives its spin box default from this
// value.
constexpr qint64 snoozeDurationMs = minuteMs;

// Hard cap on stored timers (active plus unacknowledged alarms), so a script driving the runner
// cannot grow the state file without bound.
constexpr int maxTimers = 100;
}

class DeadlineScheduler;

class RemindmeEngine : public QObject
{
    Q_OBJECT

public:
    // scheduler is injected by tests; when null the engine creates the production one (realtime
    // timerfd) and parents it to itself.
    explicit RemindmeEngine(QObject *parent = nullptr, const QString &stateFilePath = {}, DeadlineScheduler *scheduler = nullptr);

    // Snoozes a timer, extending its deadline by durationMs. A still-active timer keeps the time
    // that was left (its live entry is preferred); an expired alarm is dropped from the fired set
    // and re-armed from now. Returns false if the id is neither active nor fired.
    bool snooze(const Remindme::TimerInfo &timer, qint64 durationMs = Remindme::snoozeDurationMs);

    // Moves timers expired as of nowMs() to the fired set and emits timerExpired() for each.
    // Called by the scheduler; public so unit tests can drive expiry deterministically without
    // real-time waits.
    void checkExpiredTimers();

    // Whether an expired alarm is still awaiting Snooze/Dismiss. Fired alarms are persisted
    // across restarts, so the host can tell it has work to resume (and keep autostart on).
    bool hasPendingAlarms() const;
    // Re-emits timerExpired() for every fired alarm loaded from disk. The host calls this once
    // after wiring the signal so alarms that fired before a restart are shown again.
    void replayPendingAlarms();
    // Current time from the engine's clock: the wall clock in production, the injected clock in
    // tests. Exposed so UI built around timers does not reach for the wall clock directly.
    qint64 nowMs() const;

    // Creates a timer lasting durationSeconds and returns it, or std::nullopt when the duration is
    // out of range (no timer is created).
    std::optional<Remindme::TimerInfo> create(qint32 durationSeconds, const QString &message);
    QList<Remindme::TimerInfo> list() const;
    // Expired alarms still awaiting Snooze/Dismiss, id-ordered like list(). They are not active,
    // so the runner shows them separately instead of leaving them invisible until acknowledged.
    QList<Remindme::TimerInfo> pendingAlarms() const;
    // Whether any active timer exists / whether a timer with id exists in either set. Avoids the
    // value copy list() makes when the caller only needs a membership test; a fired alarm counts,
    // so "rme cancel <id>" can acknowledge the window that is still on screen.
    bool isEmpty() const;
    bool contains(qint32 id) const;
    // Whether another timer may be stored (see Remindme::maxTimers).
    bool isFull() const;
    bool cancel(qint32 id);
    bool cancelByMessage(const QString &message);
    // Active and fired timers whose message contains term (case-insensitive substring). Shared by
    // the "cancel by message" UI (to validate and describe the match) and cancelByMessage (to
    // remove exactly that set), so the offer and the action cannot drift apart.
    QList<Remindme::TimerInfo> findTimersByMessage(const QString &term) const;
    // Emits remindersRequested() with every active timer, soonest first (empty when none is
    // active), for the reminder overview window.
    void showReminders();

Q_SIGNALS:
    void timerExpired(const Remindme::TimerInfo &timer);
    // Emitted when reminders are requested for the active timers (e.g. from "rme list"): the
    // whole waiting set, so one window can show them together.
    void remindersRequested(const QList<Remindme::TimerInfo> &timers);
    // Emitted whenever the set of timers changes (create, cancel, expiry, snooze), with the new
    // count of active plus fired alarms; lets the host process know when the engine is out of work.
    void timerCountChanged(int timerCount);
    // Emitted after an explicit cancellation removed the entry (active or fired), so a host
    // showing that timer can drop its window. Not emitted on expiry, which presents instead.
    void timerRemoved(qint32 id);

private:
    void loadFromDisk();
    // Renames the state file aside so neither a later save nor a second corruption can destroy it.
    void preserveStateFile();
    // Writes the whole state; false when the state could not be persisted, so a caller can roll
    // back instead of reporting a change that a restart would lose.
    bool saveToDisk() const;
    void scheduleExpiryCheck();
    // Persists m_timers and m_firedAlarms, re-arms the scheduler and emits the count. False when the
    // save failed: nothing else is done and the caller must restore the previous in-memory state.
    bool commitTimers();
    // Extends deadline by durationMs, anchored to now if it has already passed (so snoozing an
    // expired timer doesn't leave it expired again immediately).
    qint64 extendedDeadline(qint64 deadline, qint64 durationMs) const;
    // Extends timer's deadline, (re-)inserts it into m_timers and commits; shared by both snooze()
    // paths. False when the save failed; the caller restores the pre-snooze state.
    bool snoozeTimer(Remindme::TimerInfo timer, qint64 durationMs);

    // Keyed by id so iteration is id-ordered: expiry alarms fire (and their dialogs stack) in
    // the order the timers were created, deterministic across runs.
    QMap<int, Remindme::TimerInfo> m_timers;
    // Expired but not yet acknowledged (Snooze/Dismiss). An id lives in exactly one of
    // m_timers/m_firedAlarms; this set is persisted so a session end does not lose the alarm.
    QMap<int, Remindme::TimerInfo> m_firedAlarms;
    QString m_stateFilePath;
    // Owned by the engine only when it created the scheduler (scheduler argument null); an
    // injected scheduler stays owned by the caller.
    DeadlineScheduler *m_scheduler = nullptr;
    int m_nextId = 1;
};
