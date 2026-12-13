#include "remindmeautostart.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KLocalizedString>

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

#include <utility>

namespace
{
const QString s_entryName{QStringLiteral("krunner-remindme.desktop")};
}

QString RemindmeAutostart::execArgument(const QString &path)
{
    // Desktop Entry spec quoting: wrap the argument in double quotes, backslash-escape the
    // characters that are special inside quotes, and double '%' (the field-code introducer, which
    // must be escaped even inside quotes). Single quotes carry no meaning in the spec.
    QString escaped = path;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    escaped.replace(QLatin1Char('`'), QStringLiteral("\\`"));
    escaped.replace(QLatin1Char('$'), QStringLiteral("\\$"));
    escaped.replace(QLatin1Char('%'), QStringLiteral("%%"));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

RemindmeAutostart::RemindmeAutostart(QString autostartDir)
    : m_autostartDir(std::move(autostartDir))
{
    if (m_autostartDir.isEmpty()) {
        // Without a writable config location there is nowhere legal to write; leave the entry path
        // empty instead of falling back to a root-relative "/autostart" and report it from setActive().
        const QString configHome = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        if (configHome.isEmpty()) {
            return;
        }
        m_autostartDir = configHome + QStringLiteral("/autostart");
    }
    m_entryPath = m_autostartDir + QLatin1Char('/') + s_entryName;
}

bool RemindmeAutostart::setActive(bool active)
{
    if (m_entryPath.isEmpty()) {
        qWarning() << "No writable autostart directory; cannot write" << s_entryName;
        return false;
    }

    const QString exec = execArgument(QCoreApplication::applicationFilePath());
    const QString name = i18n("RemindMe Timer");
    const bool hidden = !active;

    // Do not create an entry just to hide it: a user who never had a timer does not need the
    // file, and it would show up as an unused item in System Settings.
    if (!active && !QFile::exists(m_entryPath)) {
        return true;
    }

    KDesktopFile file(m_entryPath);
    // Skip rewriting only when the entry already matches everything that depends on the active
    // state, the install prefix or the current UI language. Comparing Hidden alone would keep a
    // stale Exec after the helper is reinstalled to another prefix, or a stale Name after the user
    // changes the desktop language.
    if (QFile::exists(m_entryPath)) {
        const KConfigGroup existing = file.desktopGroup();
        if (existing.readEntry("Hidden", false) == hidden && existing.readEntry("Exec", QString()) == exec && existing.readEntry("Name", QString()) == name) {
            return true;
        }
    }

    if (!QDir().mkpath(m_autostartDir)) {
        qWarning() << "Could not create autostart directory" << m_autostartDir;
        return false;
    }

    KConfigGroup group = file.desktopGroup();
    group.writeEntry("Type", QStringLiteral("Application"));
    group.writeEntry("Name", name);
    group.writeEntry("Comment", i18n("Start, list and cancel timers"));
    group.writeEntry("Icon", QStringLiteral("io.github.dcog989.remindme"));
    group.writeEntry("Exec", exec);
    group.writeEntry("Terminal", false);
    group.writeEntry("Hidden", hidden);
    if (!file.sync()) {
        qWarning() << "Could not write autostart entry" << m_entryPath;
        return false;
    }
    return true;
}
