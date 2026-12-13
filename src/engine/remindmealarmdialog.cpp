#include "remindmealarmdialog.h"

#include <QDate>
#include <QDateTime>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include <KFormat>
#include <KLocalizedString>
#include <KMessageWidget>

#include "remindmealarmnotification.h"
#include "remindmeengine.h"
#include "remindmetime.h"

namespace
{
// Text for the "overdue" line shown when an expired timer surfaces later than its deadline (e.g.
// the system was off at the time). Missing the deadline by less than the notice threshold is
// normal scheduling jitter, so an empty string is returned for a timely alarm.
QString overdueText(qint64 deadlineMs, qint64 nowMs)
{
    const qint64 overdueMs = nowMs - deadlineMs;
    if (overdueMs < Remindme::overdueNoticeThresholdMs) {
        return {};
    }
    const QDateTime scheduled = QDateTime::fromMSecsSinceEpoch(deadlineMs);
    const QDate today = QDate::currentDate();
    const QString whenDate = scheduled.date() == today ? i18n("today")
        : scheduled.date() == today.addDays(-1)        ? i18n("yesterday")
                                                       : QLocale().toString(scheduled.date(), QLocale::ShortFormat);
    const QString whenTime = QLocale().toString(scheduled.time(), QLocale::ShortFormat);
    const QString overdue = KFormat().formatDuration(overdueMs, KFormat::AbbreviatedDuration | KFormat::HideSeconds);
    return i18n("The timer was due %1 at %2.\nIt is %3 overdue.", whenDate, whenTime, overdue);
}
}

RemindmeAlarmDialog::RemindmeAlarmDialog(const Remindme::TimerInfo &timer, qint64 nowMs, QWidget *parent)
    : QDialog(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);

    setWindowTitle(i18n("RemindMe timer finished"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(Remindme::dialogPadding, Remindme::dialogPadding, Remindme::dialogPadding, Remindme::dialogPadding);
    // The same gap as the padding, so the message does not sit on the button row below it; the style
    // default leaves almost none between a scroll area's last line and the controls.
    layout->setSpacing(Remindme::dialogPadding);

    // Message and overdue line on top, the controls in a row below, so a long description never
    // squeezes the snooze/dismiss row.
    const QString overdue = overdueText(timer.deadline, nowMs);
    // A timer without a message has no text column at all, so the controls are not pushed apart
    // by a stretch of empty window.
    const bool hasText = !timer.message.isEmpty() || !overdue.isEmpty();
    // Needed by the sizing below: a scroll area reports a fixed default hint, not the text's size.
    QWidget *text = nullptr;
    QScrollArea *scroll = nullptr;
    if (hasText) {
        text = new QWidget(this);
        auto *textLayout = new QVBoxLayout(text);
        textLayout->setContentsMargins(0, 0, 0, 0);
        if (!timer.message.isEmpty()) {
            auto *messageLabel = new QLabel(timer.message, this);
            messageLabel->setTextFormat(Qt::PlainText);
            messageLabel->setWordWrap(true);
            // A single unbroken word cannot wrap, so the fixed width clips it; the tooltip is the
            // only place the whole message stays readable (see messageToolTip()).
            messageLabel->setToolTip(Remindme::messageToolTip(timer.message));
            textLayout->addWidget(messageLabel);
        }
        // A timer that expired while the system was off (e.g. a shutdown) surfaces later than its
        // deadline. Show when it was due and how long ago, so a late alarm is not mistaken for one
        // that fired on time.
        if (!overdue.isEmpty()) {
            auto *overdueLabel = new QLabel(overdue, this);
            overdueLabel->setTextFormat(Qt::PlainText);
            overdueLabel->setWordWrap(true);
            textLayout->addWidget(overdueLabel);
        }
        textLayout->addStretch();

        scroll = Remindme::makeScrollArea(text, this);
        if (const QScreen *screen = QGuiApplication::primaryScreen()) {
            scroll->setMaximumHeight(screen->availableGeometry().height() / Remindme::dialogMaxScreenHeightShare);
        }
        layout->addWidget(scroll);
    }

    auto *controls = new QHBoxLayout;
    auto *snoozeSpin = new QSpinBox(this);
    snoozeSpin->setRange(1, Remindme::maxSnoozeMinutes);
    snoozeSpin->setValue(static_cast<int>(Remindme::snoozeDurationMs / Remindme::minuteMs));
    snoozeSpin->setSuffix(i18n(" min"));
    auto *snoozeButton = new QPushButton(i18n("Snooze"), this);
    auto *dismissButton = new QPushButton(i18n("Dismiss"), this);
    // The spin box has no visible label; name it so assistive tech says what it sets.
    snoozeSpin->setAccessibleName(i18n("Snooze"));
    controls->addStretch(1);
    controls->addWidget(snoozeSpin);
    controls->addWidget(snoozeButton);
    controls->addWidget(dismissButton);
    layout->addLayout(controls);

    // Hidden until a save fails: the fixed size below is computed without it, so it only takes
    // space when there is something to say. A message widget marks the line as a problem instead of
    // leaving it to read like ordinary body text.
    m_saveFailure = new KMessageWidget(this);
    m_saveFailure->setMessageType(KMessageWidget::Warning);
    m_saveFailure->setText(i18n("Could not save the timer. The alarm is still pending."));
    m_saveFailure->hide();
    layout->addWidget(m_saveFailure);

    // Fixed to its content, like the overview: a fixed-size window cannot be dragged into KWin's
    // 150 px floor and never opens with empty space. The width is whatever the widest row needs, no
    // shared floor: one word plus the buttons would otherwise sit beside a blank column. The height
    // follows the wrapped text, capped by the scroll area above.
    layout->activate();
    setWindowFlag(Qt::MSWindowsFixedSizeDialogHint);
    const int contentWidth = qMin(layout->sizeHint().width(), Remindme::dialogMaxWidth);
    if (scroll) {
        // The scroll area's own hint is a fixed default (several times taller than one line), so
        // the window would open with empty space under a short message. Size it to the wrapped
        // text instead, keeping the screen-height cap: a longer message then scrolls inside it.
        const int textWidth =
            contentWidth - layout->contentsMargins().left() - layout->contentsMargins().right() - scroll->verticalScrollBar()->sizeHint().width();
        const int wrappedHeight = text->heightForWidth(textWidth);
        if (wrappedHeight > 0) {
            scroll->setMaximumHeight(qMin(wrappedHeight, scroll->maximumHeight()));
        }
        layout->invalidate();
    }
    setFixedSize(contentWidth, layout->sizeHint().height());

    // The buttons only ask: closing the window is the presenter's job, once the engine has saved the
    // snooze or the dismissal. A window that closed on a failed save would stop the alarm and leave
    // the entry ringing again later with nothing on screen to acknowledge it.
    connect(snoozeButton, &QPushButton::clicked, this, [this, snoozeSpin]() {
        Q_EMIT snoozeRequested(snoozeSpin->value());
    });
    connect(dismissButton, &QPushButton::clicked, this, &RemindmeAlarmDialog::dismissRequested);
    // Closing the alarm (window manager or Esc) acknowledges it too; otherwise the alarm would be
    // left pending while the process exits, and only shown again on the next activation.
    connect(this, &QDialog::rejected, this, &RemindmeAlarmDialog::dismissRequested);

    // The expiry alarm loops the "remindme" sound until the dialog closes; the notification is
    // parented here, so snoozing or dismissing (which destroys the dialog) stops the sound, and the
    // guard stops a long loop while the window stays open.
    QPointer<KNotification> sound = Remindme::makeAlarmNotification(timer.message, KNotification::LoopSound, this);
    sound->sendEvent();
    QTimer::singleShot(Remindme::maxAlarmSoundMs, this, [sound]() {
        if (sound) {
            sound->close();
        }
    });
}

void RemindmeAlarmDialog::showSaveFailure()
{
    if (m_saveFailure->isVisible()) {
        return;
    }
    m_saveFailure->show();
    // The fixed size was computed without this line; grow the height to fit it, keeping the width.
    // The message wraps, so its height follows the window width, not its own hint.
    layout()->invalidate();
    layout()->activate();
    setFixedSize(width(), layout()->hasHeightForWidth() ? heightForWidth(width()) : layout()->sizeHint().height());
}
