#include "remindmereminderlistdialog.h"

#include <QDateTime>
#include <QFont>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShowEvent>
#include <QVBoxLayout>

#include <KLocalizedString>

#include <algorithm>
#include <limits>
#include <utility>

#include "remindmealarmdialog.h"
#include "remindmeengine.h"
#include "remindmetime.h"

ReminderListDialog::ReminderListDialog(const QList<Remindme::TimerInfo> &timers, std::function<qint64()> nowMs, QWidget *parent)
    : QDialog(parent)
    , m_rowCount(timers.size())
    , m_nowMs(std::move(nowMs))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(i18n("RemindMe active timers"));
    auto *layout = new QVBoxLayout(this);
    if (timers.isEmpty()) {
        auto *empty = new QLabel(i18n("No active timers."), this);
        empty->setAlignment(Qt::AlignCenter);
        layout->addWidget(empty);
    } else {
        auto *rows = new QWidget;
        auto *rowLayout = new QVBoxLayout(rows);
        for (qsizetype i = 0; i < timers.size(); ++i) {
            // A separator between two reminders only, never above the first or below the last.
            rowLayout->addWidget(makeRow(timers.at(i), i + 1 < timers.size()));
        }
        // Surplus height goes below the rows instead of being spread between them.
        rowLayout->addStretch();

        auto *scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setWidget(rows);
        // The rows' size hint is exact because their labels do not wrap: the window opens wide and
        // tall enough to show them all. Rows never scroll sideways; a message longer than the
        // window allows is clipped (and shown as a tooltip).
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setMinimumWidth(qMin(rows->sizeHint().width(), Remindme::dialogMaxWidth));
        layout->addWidget(scroll);
    }

    // A fixed size, in both directions: on Wayland KWin ignores a client's minimum once the user
    // drags an edge and clamps to its own 150 px floor instead, so a window that opens shorter than
    // that could be grown and then never brought back. A fixed-size window cannot be dragged at all.
    // A list too long for the screen scrolls inside it.
    layout->activate();
    const QScreen *screen = QGuiApplication::primaryScreen();
    const int cap = screen ? screen->availableGeometry().height() / Remindme::dialogMaxScreenHeightShare : 0;
    const QSize content = layout->sizeHint();
    setWindowFlag(Qt::MSWindowsFixedSizeDialogHint);
    setFixedSize(qMin(qMax(Remindme::dialogMinWidth, content.width()), Remindme::dialogMaxWidth), cap > 0 ? qMin(content.height(), cap) : content.height());

    m_tick.setSingleShot(true);
    connect(&m_tick, &QTimer::timeout, this, &ReminderListDialog::refreshCountdowns);
}

void ReminderListDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    refreshCountdowns();
}

void ReminderListDialog::hideEvent(QHideEvent *event)
{
    m_tick.stop();
    QDialog::hideEvent(event);
}

void ReminderListDialog::refreshCountdowns()
{
    const qint64 now = m_nowMs();
    int nextTickMs = std::numeric_limits<int>::max();
    int widenBy = 0;
    for (const Countdown &countdown : std::as_const(m_countdowns)) {
        if (!countdown.label) {
            continue; // its row was cancelled
        }
        const qint64 remainingMs = countdown.deadline - now;
        countdown.label->setText(i18n("%1 remaining.", Remindme::formatRemainingTime(remainingMs)));
        nextTickMs = std::min(nextTickMs, Remindme::countdownTickMs(remainingMs));
        // A shorter countdown can be wider ("10 minutes" grows into "9 minutes and 59 seconds"), and
        // the window is fixed-size: widen it rather than clip the new text. Only the countdown label
        // drives this, so an over-long description is still clipped (and kept in its tooltip).
        widenBy = std::max(widenBy, countdown.label->sizeHint().width() - countdown.label->width());
    }

    if (widenBy > 0) {
        setFixedSize(qMin(width() + widenBy, Remindme::dialogMaxWidth), height());
    }
    if (nextTickMs != std::numeric_limits<int>::max()) {
        m_tick.start(nextTickMs);
    }
}

QWidget *ReminderListDialog::makeRow(const Remindme::TimerInfo &timer, bool withSeparator)
{
    auto *row = new QWidget(this);
    auto *rowLayout = new QVBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);

    auto *content = new QWidget(row);
    auto *layout = new QHBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);

    // Due time on top, the timer's description underneath. No wrapping: the window widens to the
    // longest line instead, so the row heights the layout reports are the real ones and the whole
    // list opens fully visible.
    auto *text = new QWidget(row);
    auto *textLayout = new QVBoxLayout(text);
    textLayout->setContentsMargins(0, 0, 0, 0);
    auto *dueLabel = new QLabel(i18n("Due %1.", Remindme::formatReminderTime(QDateTime::fromMSecsSinceEpoch(timer.deadline), false)), text);
    dueLabel->setTextFormat(Qt::PlainText);
    textLayout->addWidget(dueLabel);

    auto *countdownLabel = new QLabel(i18n("%1 remaining.", Remindme::formatRemainingTime(timer.deadline - m_nowMs())), text);
    countdownLabel->setTextFormat(Qt::PlainText);
    textLayout->addWidget(countdownLabel);
    m_countdowns.append({timer.deadline, countdownLabel});

    auto *descriptionLabel = new QLabel(timer.message.isEmpty() ? i18n("No description") : timer.message, text);
    descriptionLabel->setTextFormat(Qt::PlainText);
    // The <p> wrapper forces rich text: escaping alone leaves "&" visible as "&amp;" in a tooltip.
    descriptionLabel->setToolTip(QStringLiteral("<p>%1</p>").arg(timer.message.toHtmlEscaped()));
    // Italic sets the description apart from the due line above it.
    QFont descriptionFont = descriptionLabel->font();
    descriptionFont.setItalic(true);
    descriptionLabel->setFont(descriptionFont);
    if (timer.message.isEmpty()) {
        // The style's placeholder colour, so the hint reads as an absence rather than a message.
        descriptionLabel->setForegroundRole(QPalette::PlaceholderText);
    }
    textLayout->addWidget(descriptionLabel);
    layout->addWidget(text, 1);

    rowLayout->addWidget(content);

    if (withSeparator) {
        auto *separator = new QFrame(row);
        separator->setFrameShape(QFrame::HLine);
        separator->setFrameShadow(QFrame::Sunken);
        rowLayout->addWidget(separator);
    }

    auto *cancelButton = new QPushButton(i18n("Cancel timer"), content);
    layout->addWidget(cancelButton);

    // The row goes away once acted on: a cancelled timer is no longer waiting here, and leaving
    // it would show a timer that no longer matches the engine.
    const auto dropRow = [this, row]() {
        row->deleteLater();
        if (--m_rowCount <= 0) {
            close();
        }
    };
    connect(cancelButton, &QPushButton::clicked, this, [this, timer, dropRow]() {
        Q_EMIT cancelRequested(timer);
        dropRow();
    });
    return row;
}
