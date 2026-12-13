#pragma once

#include <KNotification>
#include <QString>

namespace Remindme
{
// The KNotification event ids; data/krunner-remindme.notifyrc defines [Event/<id>] for each and the
// alarm test asserts the two stay in sync.
inline constexpr char alarmEventId[] = "remindme";
inline constexpr char autostartEventId[] = "autostart";

// Builds the KNotification shared by the dialog's looping alarm and the headless one-shot: the
// "remindme" event (see data/krunner-remindme.notifyrc), the alarm title, and message, falling
// back to a generic text when the message is empty. The caller chooses the flags (LoopSound for
// the dialog alarm, CloseOnTimeout for the headless notification) and sends it.
KNotification *makeAlarmNotification(const QString &message, KNotification::NotificationFlags flags, QObject *parent);

// Tells the user that the helper could not be registered for the next login, so a timer still
// running when the session ends will not be relaunched. A popup, not an alarm: the cause is a
// permission or disk problem, and it must be visible without an alarm sound.
void notifyAutostartFailure(QObject *parent);
}
