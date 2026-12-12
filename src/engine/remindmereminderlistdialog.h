#pragma once

#include <QDialog>
#include <QList>
#include <QPointer>
#include <QTimer>

#include <functional>

#include "timerinfo.h"

class QLabel;
class QShowEvent;
class QHideEvent;

// One window for every timer still waiting, opened from "rme list". Read-only except for
// "Cancel timer", so the whole set is visible at once.
class ReminderListDialog : public QDialog
{
    Q_OBJECT

public:
    // nowMs is the engine's clock, so the countdown reads the same time source as the timers.
    explicit ReminderListDialog(const QList<Remindme::TimerInfo> &timers, std::function<qint64()> nowMs, QWidget *parent = nullptr);

Q_SIGNALS:
    // Emitted when "Cancel timer" drops that timer. Closing the window keeps every timer running.
    void cancelRequested(const Remindme::TimerInfo &timer);

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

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

    int m_rowCount = 0;
    QList<Countdown> m_countdowns;
    std::function<qint64()> m_nowMs;
    QTimer m_tick;
};
