#include "remindmeautostart.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KLocalizedString>

#include <QCoreApplication>
#include <QFile>
#include <QObject>
#include <QTemporaryDir>
#include <QTest>

class RemindmeAutostartTest : public QObject
{
    Q_OBJECT

private:
    QScopedPointer<QTemporaryDir> tempDir;

    QString entryPath() const
    {
        return tempDir->path() + QStringLiteral("/krunner-remindme.desktop");
    }

    bool hidden(bool defaultHidden) const
    {
        KDesktopFile file(entryPath());
        return file.desktopGroup().readEntry("Hidden", defaultHidden);
    }

private Q_SLOTS:
    void initTestCase()
    {
        // The app sets this in main(); without it i18n() warns on every call. The autotest domain
        // has no catalog, so the entry text stays in the source language on any desktop.
        KLocalizedString::setApplicationDomain(QByteArrayLiteral("remindme-autotest"));
    }

    void init()
    {
        tempDir.reset(new QTemporaryDir);
        QVERIFY(tempDir->isValid());
    }

    void cleanup()
    {
        tempDir.reset();
    }

    void testEnableWritesRunnableEntry()
    {
        RemindmeAutostart autostart(tempDir->path());
        QVERIFY(autostart.setActive(true));

        QVERIFY(QFile::exists(entryPath()));
        QCOMPARE(hidden(true), false); // enabled
        KDesktopFile file(entryPath());
        QCOMPARE(file.desktopGroup().readEntry("Type"), QStringLiteral("Application"));
        // The Exec argument is double-quoted per the Desktop Entry spec, not single-quoted
        QCOMPARE(file.desktopGroup().readEntry("Exec"), RemindmeAutostart::execArgument(QCoreApplication::applicationFilePath()));
    }

    void testExecArgumentQuoting()
    {
        QCOMPARE(RemindmeAutostart::execArgument(QStringLiteral("/usr/bin/krunner-remindme")), QStringLiteral("\"/usr/bin/krunner-remindme\""));
        QCOMPARE(RemindmeAutostart::execArgument(QStringLiteral("/opt/with space/bin")), QStringLiteral("\"/opt/with space/bin\""));
        // '%' introduces a field code and must be doubled even inside a quoted argument
        QCOMPARE(RemindmeAutostart::execArgument(QStringLiteral("/opt/100%")), QStringLiteral("\"/opt/100%%\""));
        // Double quotes and backslashes are escaped for the spec's quoted form
        QCOMPARE(RemindmeAutostart::execArgument(QStringLiteral("a\"b\\c")), QStringLiteral("\"a\\\"b\\\\c\""));
        // A dollar sign and a backtick are special inside quotes too and need the same backslash
        QCOMPARE(RemindmeAutostart::execArgument(QStringLiteral("/opt/a$b`c")), QStringLiteral("\"/opt/a\\$b\\`c\""));
    }

    void testInactiveDoesNotCreateEntry()
    {
        // A user who never started a timer does not need an unused entry in System Settings.
        RemindmeAutostart autostart(tempDir->path());
        autostart.setActive(false);
        QVERIFY(!QFile::exists(entryPath()));
    }

    void testCreatesMissingDirectory()
    {
        // On a fresh account the autostart directory may not exist yet; the entry is what makes a
        // pending timer fire after the next login, so the write must create the directory.
        const QString missingDir = tempDir->path() + QStringLiteral("/nested/autostart");
        RemindmeAutostart autostart(missingDir);
        autostart.setActive(true);
        QVERIFY(QFile::exists(missingDir + QStringLiteral("/krunner-remindme.desktop")));
    }

    void testQuotedExecRoundTripsSpecialCharacters()
    {
        // The quoting is only useful if it survives KConfig's own escaping: a path containing the
        // characters the Desktop Entry spec calls special must read back unchanged.
        const QString path = QStringLiteral("/opt/100%/a$b`c\"d\\e");
        KDesktopFile file(entryPath());
        file.desktopGroup().writeEntry("Exec", RemindmeAutostart::execArgument(path));
        QVERIFY(file.sync());

        KDesktopFile reread(entryPath());
        QCOMPARE(reread.desktopGroup().readEntry("Exec"), RemindmeAutostart::execArgument(path));
    }

    void testStaleExecIsRewritten()
    {
        // An entry left by an install under another prefix must be updated to the current path,
        // even though Hidden already matches.
        KDesktopFile file(entryPath());
        KConfigGroup group = file.desktopGroup();
        group.writeEntry("Type", QStringLiteral("Application"));
        group.writeEntry("Exec", QStringLiteral("\"/old/prefix/krunner-remindme\""));
        group.writeEntry("Hidden", false);
        file.sync();

        RemindmeAutostart autostart(tempDir->path());
        autostart.setActive(true);

        KDesktopFile result(entryPath());
        const QString exec = result.desktopGroup().readEntry("Exec");
        QVERIFY(exec != QStringLiteral("\"/old/prefix/krunner-remindme\""));
        QVERIFY(exec.startsWith(QLatin1Char('"')));
    }

    void testStaleNameIsRewritten()
    {
        // The entry's name is translated when it is written, so a change of the desktop language
        // must rewrite it too; otherwise System Settings keeps the old spelling for good.
        RemindmeAutostart autostart(tempDir->path());
        QVERIFY(autostart.setActive(true));

        KDesktopFile file(entryPath());
        KConfigGroup group = file.desktopGroup();
        group.writeEntry("Name", QStringLiteral("Old name"));
        QVERIFY(file.sync());

        QVERIFY(autostart.setActive(true));

        KDesktopFile result(entryPath());
        QCOMPARE(result.desktopGroup().readEntry("Name"), i18n("RemindMe Timer"));
    }

    void testWriteFailureIsReported()
    {
        // A directory that cannot be created (its parent is a regular file) leaves no entry, so a
        // pending timer would never be relaunched; the caller must learn that, not just the log.
        QFile blocker(tempDir->path() + QStringLiteral("/blocker"));
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.close();

        RemindmeAutostart autostart(blocker.fileName() + QStringLiteral("/autostart"));
        QVERIFY(!autostart.setActive(true));
    }

    void testDisableHidesEntry()
    {
        RemindmeAutostart autostart(tempDir->path());
        autostart.setActive(true);
        autostart.setActive(false);

        QVERIFY(hidden(false)); // disabled
        // The entry is retained (Hidden=true) so it can be re-enabled without recreating it.
        QVERIFY(QFile::exists(entryPath()));
    }

    void testReenableAfterDisable()
    {
        RemindmeAutostart autostart(tempDir->path());
        autostart.setActive(true);
        autostart.setActive(false);
        autostart.setActive(true);

        QCOMPARE(hidden(true), false); // enabled again
    }

    void testNoRewriteWhenStateUnchanged()
    {
        RemindmeAutostart autostart(tempDir->path());
        autostart.setActive(true); // create the entry with the current Exec

        QFile first(entryPath());
        QVERIFY(first.open(QIODevice::ReadOnly));
        const QByteArray original = first.readAll();
        first.close();

        autostart.setActive(true); // already enabled and current, must not touch the entry

        QFile second(entryPath());
        QVERIFY(second.open(QIODevice::ReadOnly));
        QCOMPARE(second.readAll(), original);
    }
};

QTEST_GUILESS_MAIN(RemindmeAutostartTest)

#include "remindmeautostarttest.moc"
