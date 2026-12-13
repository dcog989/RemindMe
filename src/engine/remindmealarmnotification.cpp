#include "remindmealarmnotification.h"

#include <KLocalizedString>

namespace Remindme
{
KNotification *makeAlarmNotification(const QString &message, KNotification::NotificationFlags flags, QObject *parent)
{
    auto *notification = new KNotification(QString::fromLatin1(alarmEventId), flags, parent);
    notification->setTitle(i18n("Timer finished"));
    notification->setText(message.isEmpty() ? i18n("Your timer has finished") : message);
    return notification;
}

void notifyAutostartFailure(QObject *parent)
{
    auto *notification = new KNotification(QString::fromLatin1(autostartEventId), KNotification::CloseOnTimeout, parent);
    notification->setTitle(i18n("RemindMe cannot start at login"));
    notification->setText(i18n("A pending timer may be lost when you log out. Check that the autostart folder is writable."));
    // The parent outlives it, so a closed notification would otherwise stay its child (and keep its
    // text) for the rest of the process.
    QObject::connect(notification, &KNotification::closed, notification, &QObject::deleteLater);
    notification->sendEvent();
}
}
