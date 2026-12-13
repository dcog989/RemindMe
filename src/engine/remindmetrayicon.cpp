#include "remindmetrayicon.h"

#include <QApplication>
#include <QDateTime>
#include <QGuiApplication>

#include <KLocalizedString>

#include <algorithm>

#include "remindmeengine.h"
#include "remindmetime.h"

RemindmeTrayIcon::RemindmeTrayIcon(RemindmeEngine &engine, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
    , m_icon(this)
{
    // Headless contexts (CI, no desktop) have no tray to add to; the engine still works.
    if (QGuiApplication::platformName() == QLatin1String("offscreen")) {
        return;
    }

    m_icon.setIcon(QApplication::windowIcon());
    connect(&m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger) {
            m_engine.showReminders();
        }
    });
    // Create, cancel, expiry and snooze all land here; the deadline itself never changes without
    // one of them. The tick refreshes the countdown, and since it re-reads the deadline it also
    // fixes the "today at ..." wording after midnight.
    connect(&m_engine, &RemindmeEngine::timerCountChanged, this, [this]() {
        refresh();
    });
    m_tick.setSingleShot(true);
    connect(&m_tick, &QTimer::timeout, this, [this]() {
        refresh();
    });

    refresh();
}

void RemindmeTrayIcon::refresh()
{
    const QList<Remindme::TimerInfo> timers = m_engine.list();
    if (timers.isEmpty()) {
        m_tick.stop();
        m_icon.hide();
        return;
    }

    const auto next = std::ranges::min_element(timers, {}, &Remindme::TimerInfo::deadline);
    const qint64 remainingMs = next->deadline - m_engine.nowMs();
    const QString deadline = Remindme::formatReminderTime(QDateTime::fromMSecsSinceEpoch(next->deadline), false);
    m_icon.setToolTip(i18n("Next reminder due %1", deadline) + QLatin1Char('\n') + i18n("%1 remaining", Remindme::formatRemainingTime(remainingMs)));
    if (!m_icon.isVisible()) {
        m_icon.show();
    }
    m_tick.start(Remindme::countdownTickMs(remainingMs));
}
