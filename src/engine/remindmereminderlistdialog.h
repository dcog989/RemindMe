#pragma once

#include <QDialog>
#include <QList>
#include <QPointer>
#include <QTimer>

#include <functional>

#include "timerinfo.h"

class QLabel;
class QEvent;
class QShowEvent;
class QHideEvent;
class QVBoxLayout;

// One window for every timer still waiting, opened from "rme list". Read-only except for
// "Cancel timer", so the whole set is visible at once.
class ReminderListDialog : public QDialog
{
    Q_OBJECT

public:
    // nowMs is the engine's clock, so the countdown reads the same time source as the timers.
    explicit ReminderListDialog(const QList<Remindme::TimerInfo> &timers, std::function<qint64()> nowMs, QWidget *parent = nullptr);

    // Rebuilds the rows from the current timer set. The window stays open and keeps its place, so a
    // timer created or cancelled elsewhere shows up (or goes) while the user is watching. The set is
    // ordered here, not by the caller: whichever source supplies it, the next deadline is on top.
    void setTimers(QList<Remindme::TimerInfo> timers);

Q_SIGNALS:
    // Emitted when "Cancel timer" drops that timer. Closing the window keeps every timer running.
    void cancelRequested(const Remindme::TimerInfo &timer);

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    // Keeps a description's tooltip only while its label is too narrow for the text.
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    // withSeparator draws the divider below the row, so only the gaps between reminders get one.
    QWidget *makeRow(const Remindme::TimerInfo &timer, bool withSeparator);
    // Rewrites every "remaining" line and arms the next single-shot. Only runs while the window is
    // visible, so a closed overview costs nothing.
    void refreshCountdowns();

    struct Countdown {
        qint64 deadline;
        QPointer<QLabel> label;
    };

    QVBoxLayout *m_layout = nullptr;
    QList<Countdown> m_countdowns;
    std::function<qint64()> m_nowMs;
    QTimer m_tick;
};
