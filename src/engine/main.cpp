#include <QApplication>
#include <QDBusConnection>
#include <QDir>
#include <QIcon>
#include <QLockFile>
#include <QStandardPaths>
#include <QTimer>

#include <KLocalizedString>

#include "remindmeadaptor.h"
#include "remindmealarmnotification.h"
#include "remindmealarmpresenter.h"
#include "remindmeautostart.h"
#include "remindmeengine.h"
#include "remindmetrayicon.h"

namespace
{
// The D-Bus service KRunner auto-activates and talks to, injected by CMake
// (REMINDME_DBUS_SERVICE_NAME) so the service file, .desktop and this registration cannot drift.
const QString s_serviceName = QStringLiteral(REMINDME_DBUS_SERVICE_NAME);

// Grace period for the idle-activation fallback below: long enough for any pending D-Bus call
// to arrive before the process gives up and exits.
constexpr int idleQuitFallbackMs = 30 * 1000;
}

int main(int argc, char **argv)
{
    // Allow the runner to start in headless environments, where it degrades to the
    // sound-only alarm instead of failing to create a window.
    if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }

    QApplication app(argc, argv);
    // Deliberately no organizationName: QStandardPaths::AppDataLocation must stay
    // ~/.local/share/krunner-remindme so existing timers.json keeps being found.
    const QString appName = QStringLiteral("krunner-remindme");
    app.setApplicationName(appName);
    app.setOrganizationDomain(QStringLiteral("io.github.dcog989"));
    // The Wayland app id and the window icon both come from this name: KWin looks up
    // krunner-remindme.desktop (installed from data/) and pulls its name and icon from there. The
    // icon is also set explicitly so the alarm window is not generic on X11.
    app.setDesktopFileName(appName);
    QIcon icon = QIcon::fromTheme(QStringLiteral("io.github.dcog989.remindme"));
    if (icon.isNull()) {
        // Fall back to the Breeze stopwatch when running from a build tree, where our own icon
        // (data/io.github.dcog989.remindme.svg) is not installed into the theme yet.
        icon = QIcon::fromTheme(QStringLiteral("kronometer"));
    }
    app.setWindowIcon(icon);
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("krunner_remindme"));
    // Windowed, but closing the last alarm dialog must not quit the process and drop the
    // remaining timers; the process only exits once the engine reports nothing left to do.
    app.setQuitOnLastWindowClosed(false);

    // Build the object tree before taking the service name: the bus delivers a Match() call as
    // soon as the name is owned, so the object must already exist. The instance lock below keeps
    // the state side effects single when a second starter races this one; the service name check
    // remains the protocol-level guard.
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qWarning() << "No D-Bus session bus available; cannot start" << s_serviceName;
        return 1;
    }
    // Guard before the engine's state load: a second starter (the autostart entry racing a manual
    // launch) must not read, back up or rewrite timers.json. The D-Bus name check below stays the
    // protocol-level guard; this one keeps the state side effects single too.
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QLockFile instanceLock(dataDir + QStringLiteral("/instance.lock"));
    // The helper holds this lock for as long as a timer runs, possibly hours. QLockFile's default
    // 30 s stale time would let a second starter delete a live lock, so disable only the age-based
    // check; a dead PID is still detected and its lock removed.
    instanceLock.setStaleLockTime(0);
    if (!dataDir.isEmpty()) {
        if (!QDir().mkpath(dataDir)) {
            qWarning() << "Could not create the state directory" << dataDir;
        } else if (!instanceLock.tryLock()) {
            qWarning() << "Another RemindMe instance is already running; exiting";
            return 1;
        }
    }

    RemindmeEngine engine;
    new RemindmeAdaptor(&engine);
    if (!bus.registerObject(QStringLiteral("/"), &engine)) {
        qWarning() << "Could not register D-Bus object for" << s_serviceName;
        return 1;
    }
    if (!bus.registerService(s_serviceName)) {
        qWarning() << "Another instance already owns" << s_serviceName << "; exiting";
        bus.unregisterObject(QStringLiteral("/"));
        return 1;
    }

    // Enable the autostart entry while a timer or an unacknowledged alarm exists so it is
    // relaunched next login, and disable it once none are left so an idle helper is not started
    // at every login. The initial call reconciles a leftover enabled entry after a hard shutdown
    // that left no timer behind.
    RemindmeAutostart autostart;
    // Without the entry a timer still running when the session ends never rings, so report a failed
    // write once instead of only logging it; the next count change retries the write anyway.
    bool autostartFailureReported = false;
    const auto syncAutostart = [&autostart, &autostartFailureReported, &app](bool active) {
        if (autostart.setActive(active) || autostartFailureReported) {
            return;
        }
        autostartFailureReported = true;
        Remindme::notifyAutostartFailure(&app);
    };
    syncAutostart(!engine.isEmpty() || engine.hasPendingAlarms());
    QObject::connect(&engine, &RemindmeEngine::timerCountChanged, &engine, [&syncAutostart](int timerCount) {
        syncAutostart(timerCount > 0);
    });

    // Owns alarm/reminder presentation and tracks whether anything is still on screen.
    AlarmPresenter presenter(engine);

    // Visible only while reminders wait; clicking it opens the reminder overview.
    RemindmeTrayIcon tray(engine);

    // Exit when there is nothing left to do; D-Bus activation restarts the helper on demand.
    // Release the lock and drop the service name first so a call racing the exit is routed to a
    // freshly activated helper instead of this process's torn-down object tree.
    const auto tryQuit = [&]() {
        if (engine.isEmpty() && !presenter.isPresenting()) {
            // The fresh process must be able to take the lock while this one finishes tearing
            // down; otherwise its tryLock() fails and the racing call gets no runner.
            instanceLock.unlock();
            QDBusConnection::sessionBus().unregisterService(s_serviceName);
            app.quit();
        }
    };

    QObject::connect(&engine, &RemindmeEngine::timerExpired, &presenter, [&presenter](const Remindme::TimerInfo &timer) {
        presenter.presentExpiry(timer);
    });
    QObject::connect(&engine, &RemindmeEngine::remindersRequested, &presenter, &AlarmPresenter::presentReminders);
    // The last alarm window or in-flight sound going away may have removed the last reason to stay
    // alive (e.g. a cancel-by-dismissal, whose count change fired while the window was still
    // open), so re-check idleness.
    QObject::connect(&presenter, &AlarmPresenter::presentationsFinished, &app, tryQuit);
    // Whenever the engine's timer set changes (create, cancel, expiry, snooze), exit when
    // nothing remains; the engine persists its full state on every change first.
    QObject::connect(&engine, &RemindmeEngine::timerCountChanged, &app, tryQuit);

    // Re-present alarms that fired before this process started (e.g. the session ended while a
    // dialog was open). The engine loaded them from the persisted "fired" entries; showing them
    // now also keeps the presenter busy so tryQuit() cannot drop them.
    engine.replayPendingAlarms();

    // One-shot fallback for the single case that emits no count change: an activation that
    // only queried an already-empty state. Give any pending call time to arrive, then exit
    // if the service is still idle instead of lingering as a permanent background process.
    QTimer::singleShot(idleQuitFallbackMs, &app, [&tryQuit]() {
        tryQuit();
    });

    return app.exec();
}
