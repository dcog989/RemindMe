#include "remindmereminderlistdialog.h"

#include <QDateTime>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QIcon>
#include <QLabel>
#include <QLayoutItem>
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

#include "remindmeengine.h"
#include "remindmetime.h"
#include "remindmeui.h"

namespace
{
// Logical size of the icon that badges each row's due line, matching the text height beside it.
constexpr int rowIconSize = 16;
// Gap above and below the divider between two reminders, so it reads as a separator instead of
// hugging the description line above it.
constexpr int dividerGap = 10;
}

ReminderListDialog::ReminderListDialog(const QList<Remindme::TimerInfo> &timers, std::function<qint64()> nowMs, QWidget *parent)
    : QDialog(parent)
    , m_nowMs(std::move(nowMs))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(i18n("RemindMe active timers"));
    m_layout = new QVBoxLayout(this);

    // A fixed size, in both directions: on Wayland KWin ignores a client's minimum once the user
    // drags an edge and clamps to its own 150 px floor instead, so a window that opens shorter than
    // that could be grown and then never brought back. A fixed-size window cannot be dragged at all.
    // A list too long for the screen scrolls inside it.
    setWindowFlag(Qt::MSWindowsFixedSizeDialogHint);

    m_tick.setSingleShot(true);
    connect(&m_tick, &QTimer::timeout, this, &ReminderListDialog::refreshCountdowns);

    setTimers(timers);
}

void ReminderListDialog::setTimers(QList<Remindme::TimerInfo> timers)
{
    // Soonest deadline first, whatever order the caller supplied: the timer about to expire is the
    // one the user opened this window for. Stable, so equal deadlines keep the caller's id order.
    std::ranges::stable_sort(timers, {}, &Remindme::TimerInfo::deadline);

    // Rebuilding the whole list beats patching it: a row's height and the window's fixed size both
    // follow the set, and a cancel from here must not leave the row of a timer that is gone.
    while (QLayoutItem *item = m_layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->deleteLater();
        }
        delete item;
    }
    m_countdowns.clear();

    // The list runs to the window's right edge so its scroll bar sits there, where the user looks for
    // it; the rows then carry that right padding themselves. The empty state has nothing to scroll,
    // so it keeps the shared padding on all four sides.
    const bool listScrolls = !timers.isEmpty();
    m_layout->setContentsMargins(Remindme::dialogPadding, Remindme::dialogPadding, listScrolls ? 0 : Remindme::dialogPadding, Remindme::dialogPadding);

    QWidget *content = nullptr;
    // The scrolled rows, when there are any. QScrollArea reports a hint bounded to a fixed number of
    // text lines, shorter than a long list and than the screen cap below, so the window is sized from
    // the rows' own hint instead: their labels never wrap, so it is the real height.
    QWidget *rows = nullptr;
    if (timers.isEmpty()) {
        auto *empty = new QLabel(i18n("No active timers."), this);
        empty->setAlignment(Qt::AlignCenter);
        empty->setForegroundRole(QPalette::PlaceholderText);
        m_layout->addWidget(empty);
        content = empty;
    } else {
        rows = new QWidget;
        auto *rowLayout = new QVBoxLayout(rows);
        // The right padding the dialog gives up for the scroll bar, so the rows stay clear of it.
        rowLayout->setContentsMargins(0, 0, Remindme::dialogPadding, 0);
        // Each row brings its own divider gap, so the list adds none between rows.
        rowLayout->setSpacing(0);
        for (qsizetype i = 0; i < timers.size(); ++i) {
            // A separator between two reminders only, never above the first or below the last.
            rowLayout->addWidget(makeRow(timers.at(i), i + 1 < timers.size()));
        }
        // Surplus height goes below the rows instead of being spread between them.
        rowLayout->addStretch();

        // The rows' size hint is exact because their labels do not wrap: the window opens wide and
        // tall enough to show them all.
        auto *scroll = Remindme::makeScrollArea(rows, this);
        scroll->setMinimumWidth(qMin(rows->sizeHint().width(), Remindme::dialogMaxWidth));
        m_layout->addWidget(scroll);
        content = scroll;
    }
    // A child added to an already visible window stays hidden until shown, and a hidden item is left
    // out of the layout's hint: without this the rebuilt content measured 0 and the window collapsed
    // to its margins on the first update.
    content->show();

    // The fixed size follows the rebuilt content, capped by the screen and the shared limits.
    m_layout->activate();
    m_layout->activate();
    const QScreen *screen = QGuiApplication::primaryScreen();
    const int cap = screen ? screen->availableGeometry().height() / Remindme::dialogMaxScreenHeightShare : 0;
    const QSize contentHint = rows ? rows->sizeHint().grownBy(m_layout->contentsMargins()) : m_layout->sizeHint();
    setFixedSize(qMin(qMax(Remindme::dialogMinWidth, contentHint.width()), Remindme::dialogMaxWidth),
                 cap > 0 ? qMin(contentHint.height(), cap) : contentHint.height());

    // The rows are new, so their countdowns are too: arm the tick again while the window is showing.
    if (isVisible()) {
        refreshCountdowns();
    }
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

bool ReminderListDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Resize) {
        if (auto *label = qobject_cast<QLabel *>(watched)) {
            // Labels never wrap, so a message wider than its column is cut off; only then is the
            // tooltip the one place the whole text stays readable. A message that fits needs none.
            label->setToolTip(label->sizeHint().width() > label->width() ? Remindme::messageToolTip(label->text()) : QString());
        }
    }
    return QDialog::eventFilter(watched, event);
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
    // The divider owns the whole gap between two rows (the list keeps no spacing of its own), so it
    // gets a gap above and the same one below via the row's bottom margin.
    rowLayout->setContentsMargins(0, 0, 0, withSeparator ? dividerGap : 0);
    rowLayout->setSpacing(dividerGap);

    auto *content = new QWidget(row);
    auto *layout = new QHBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);

    // Due time on top, the timer's description underneath. No wrapping: the window widens to the
    // longest line instead, so the row heights the layout reports are the real ones and the whole
    // list opens fully visible.
    auto *text = new QWidget(row);
    auto *textLayout = new QVBoxLayout(text);
    textLayout->setContentsMargins(0, 0, 0, 0);
    // The due line is badged with the plugin's icon (the application icon, set in main.cpp from the
    // theme), so a row is recognisably a RemindMe reminder.
    auto *dueRow = new QHBoxLayout;
    dueRow->setContentsMargins(0, 0, 0, 0);
    const QIcon appIcon = QGuiApplication::windowIcon();
    if (!appIcon.isNull()) {
        auto *badge = new QLabel(text);
        badge->setPixmap(appIcon.pixmap(QSize(rowIconSize, rowIconSize), text->devicePixelRatioF()));
        dueRow->addWidget(badge);
    }
    auto *dueLabel = new QLabel(i18n("Due %1.", Remindme::formatReminderTime(QDateTime::fromMSecsSinceEpoch(timer.deadline), false)), text);
    dueLabel->setTextFormat(Qt::PlainText);
    dueRow->addWidget(dueLabel);
    // The row is as wide as the text column; without this, the surplus would be split between the
    // badge and the label, pushing the due text far away from the icon.
    dueRow->addStretch(1);
    textLayout->addLayout(dueRow);

    auto *countdownLabel = new QLabel(i18n("%1 remaining.", Remindme::formatRemainingTime(timer.deadline - m_nowMs())), text);
    countdownLabel->setTextFormat(Qt::PlainText);
    textLayout->addWidget(countdownLabel);
    m_countdowns.append({.deadline = timer.deadline, .label = countdownLabel});

    auto *descriptionLabel = new QLabel(timer.message.isEmpty() ? i18n("No description") : timer.message, text);
    descriptionLabel->setTextFormat(Qt::PlainText);
    if (!timer.message.isEmpty()) {
        // No tooltip yet: eventFilter() adds it only while the text does not fit, so hovering a
        // message that is fully visible stays quiet.
        descriptionLabel->installEventFilter(this);
    }
    // The style's placeholder colour, not a font of its own, so a hint reads as an absence (same as
    // the empty state) and follows the theme's light or dark palette.
    if (timer.message.isEmpty()) {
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

    // A regular button, like the alarm window's controls, with the same theme icon as KRunner's
    // cancel action for a timer, so cancelling reads the same in both places (the theme draws it as
    // a red X where it treats it as a negative action). The name says which timer it drops.
    auto *cancelButton = new QPushButton(i18n("Cancel timer"), content);
    cancelButton->setIcon(QIcon::fromTheme(QString::fromLatin1(Remindme::cancelActionIconName)));
    cancelButton->setAccessibleName(i18n("Cancel timer #%1", timer.id));
    cancelButton->setToolTip(cancelButton->accessibleName());
    layout->addWidget(cancelButton);

    // Only ask: the engine's change signal rebuilds this list, so a failed cancellation keeps the
    // row (the timer is still waiting) instead of hiding a timer that survived.
    connect(cancelButton, &QPushButton::clicked, this, [this, timer]() {
        Q_EMIT cancelRequested(timer);
    });
    return row;
}
