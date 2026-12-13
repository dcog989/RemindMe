#include "remindmetime.h"

#include <KLocalizedString>
#include <QLocale>
#include <QObject>
#include <QTest>

using namespace Remindme;

class RemindmeTimeTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        // A domain with no installed catalog, so i18n returns the source strings the assertions spell out.
        KLocalizedString::setApplicationDomain(QByteArrayLiteral("remindme-autotest"));
    }

    void testBareNumberIsMinutes()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral("5"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 5 * 60);
        QVERIFY(duration.message.isEmpty());
    }

    void testSecondsUnit()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral("20s"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 20);
    }

    void testMinutesUnit()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral("4m"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 4 * 60);
    }

    void testHoursUnit()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral("4h"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 4 * 3600);
    }

    void testMinutesSeconds()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral("5:30"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 5 * 60 + 30);
    }

    void testHoursMinutesSeconds()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral("4:15:30"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 4 * 3600 + 15 * 60 + 30);
    }

    void testMessage()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral("8 pasta is ready!"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 8 * 60);
        QCOMPARE(duration.message, QStringLiteral("pasta is ready!"));
    }

    void testMessageLengthIsBounded()
    {
        // A pasted document must not land in the state file or in every KRunner row that shows it.
        const QString longMessage(maxMessageLength * 2, QLatin1Char('x'));
        const Duration duration = parseDurationAndMessage(QStringLiteral("5 ") + longMessage);
        QVERIFY(duration.valid);
        QCOMPARE(duration.message.size(), maxMessageLength);
    }

    void testCaseInsensitiveUnit()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral("20S"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 20);
    }

    void testNativeDigits()
    {
        // The parser reads numbers through the system locale, so a native digit set parses
        // where the C-locale QString::toInt would reject it. Restore the locale immediately.
        QLocale::setDefault(QLocale(QLocale::Arabic));
        const Duration duration = parseDurationAndMessage(QStringLiteral("٥"));
        QLocale::setDefault(QLocale::c());
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 5 * 60);
    }

    void testFractionalBareNumberIsFractionOfMinute()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral(".5"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 30);
    }

    void testFractionalMinutesUnit()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral(".5m"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 30);
    }

    void testFractionalHoursUnit()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral(".5h"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 30 * 60);
    }

    void testFractionalSecondsUnit()
    {
        const Duration duration = parseDurationAndMessage(QStringLiteral(".5s"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 1);
    }

    void testFractionalCommaLocale()
    {
        // In a comma-decimal locale a fraction is written with ',', and the ASCII dot a numeric
        // keypad emits is accepted as an alias for it. Restore the locale immediately.
        const QLocale previous = QLocale();
        QLocale::setDefault(QLocale(QLocale::German));
        const Duration comma = parseDurationAndMessage(QStringLiteral("0,5"));
        const Duration dot = parseDurationAndMessage(QStringLiteral("0.5"));
        QLocale::setDefault(previous);
        QVERIFY(comma.valid);
        QCOMPARE(comma.seconds, 30);
        QVERIFY(dot.valid);
        QCOMPARE(dot.seconds, 30);
    }

    void testGroupedNumberStaysWhole()
    {
        // In a dot-grouping locale "1.500" is 1500 minutes, not 1.5, while a one-digit fraction
        // still uses the dot alias.
        const QLocale previous = QLocale();
        QLocale::setDefault(QLocale(QLocale::German));
        const Duration grouped = parseDurationAndMessage(QStringLiteral("1.500"));
        const Duration fraction = parseDurationAndMessage(QStringLiteral("1.5"));
        const Duration leadingZero = parseDurationAndMessage(QStringLiteral("0.500h"));
        QLocale::setDefault(previous);
        QVERIFY(grouped.valid);
        QCOMPARE(grouped.seconds, 1500 * 60);
        QVERIFY(fraction.valid);
        QCOMPARE(fraction.seconds, 90);
        QVERIFY(leadingZero.valid);
        QCOMPARE(leadingZero.seconds, 30 * 60);
    }

    void testEnglishGroupSeparator()
    {
        const QLocale previous = QLocale();
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        const Duration grouped = parseDurationAndMessage(QStringLiteral("1,234"));
        const Duration partialGroup = parseDurationAndMessage(QStringLiteral("1,5"));
        QLocale::setDefault(previous);
        // Well-formed grouping is a whole number; a partial group is not a fraction.
        QVERIFY(grouped.valid);
        QCOMPARE(grouped.seconds, 1234 * 60);
        QVERIFY(!partialGroup.valid);
    }

    void testDocumentedFractionHasWholePart()
    {
        // README documents "5.5" as 5 minutes 30 seconds.
        const Duration duration = parseDurationAndMessage(QStringLiteral("5.5"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, 5 * 60 + 30);
    }

    void testFormatReminderTime()
    {
        const QDate today = QDate::currentDate();
        const QTime time(14, 30);
        const QString timeText = QLocale().toString(time, QLocale::ShortFormat);

        const QString todayText = formatReminderTime(QDateTime(today, time));
        QVERIFY(todayText.startsWith(QStringLiteral("Today at ")));
        QVERIFY(todayText.endsWith(timeText));
        QVERIFY(formatReminderTime(QDateTime(today, time), false).startsWith(QStringLiteral("today at ")));

        const QString tomorrowText = formatReminderTime(QDateTime(today.addDays(1), time));
        QVERIFY(tomorrowText.startsWith(QStringLiteral("Tomorrow at ")));
        QVERIFY(tomorrowText.endsWith(timeText));

        const QString laterText = formatReminderTime(QDateTime(today.addDays(5), time));
        QVERIFY(!laterText.contains(QLatin1String("Today")));
        QVERIFY(!laterText.contains(QLatin1String("Tomorrow")));
        QVERIFY(laterText.contains(QLocale().toString(today.addDays(5), QLocale::ShortFormat)));
        QVERIFY(laterText.endsWith(timeText));
    }

    void testRemainingTimeDropsSecondsFromTenMinutes()
    {
        // From ten minutes up a sub-minute difference does not change the text: no seconds shown.
        QCOMPARE(formatRemainingTime(10 * 60 * 1000 + 30 * 1000), formatRemainingTime(10 * 60 * 1000 + 59 * 1000));
        // Below ten minutes every second counts.
        QVERIFY(formatRemainingTime(10 * 60 * 1000 - 1000) != formatRemainingTime(10 * 60 * 1000 - 2000));
        // A passed deadline reads as zero, never as a negative countdown.
        QCOMPARE(formatRemainingTime(-5000), formatRemainingTime(0));
    }

    void testRemainingTimeDropsHoursFromTenDays()
    {
        constexpr qint64 day = 24 * 60 * 60 * 1000;
        constexpr qint64 hour = 60 * 60 * 1000;
        // From ten days up an hour of difference does not change the text: no hours shown.
        QCOMPARE(formatRemainingTime(10 * day + 5 * hour), formatRemainingTime(10 * day + 6 * hour));
        // Below ten days the hours still count.
        QVERIFY(formatRemainingTime(9 * day + 23 * hour) != formatRemainingTime(9 * day + 22 * hour));
    }

    void testCountdownTickWaitsForTheNextChange()
    {
        // The wording floors the remaining time, so it changes one millisecond after a unit
        // boundary, never on the boundary itself.
        QCOMPARE(countdownTickMs(9 * 60 * 1000 + 500), 501); // next whole second
        QCOMPARE(countdownTickMs(9 * 60 * 1000), 1); // a boundary: the change is 1 ms away
        QCOMPARE(countdownTickMs(10 * 60 * 1000 + 30000), 30001); // next whole minute
        // At the ten-minute threshold the next change is a second away, not a minute: returning a
        // full minute here froze "10 minutes" for 60 s and skipped the 9-minute wording entirely.
        QCOMPARE(countdownTickMs(10 * 60 * 1000), 1);
        QCOMPARE(countdownTickMs(2 * 60 * 60 * 1000), 1); // an exact hour is a boundary too
        // Above ten days the text changes at the next day boundary, not every minute.
        constexpr qint64 day = 24 * 60 * 60 * 1000;
        constexpr qint64 hour = 60 * 60 * 1000;
        QCOMPARE(countdownTickMs(10 * day + 5 * hour), 5 * hour + 1);
        QCOMPARE(countdownTickMs(10 * day), 1); // the day boundary is 1 ms away
        QCOMPARE(countdownTickMs(-5000), 1000); // never zero: a zero interval would spin
    }

    void testZeroIsInvalid()
    {
        QVERIFY(!parseDurationAndMessage(QStringLiteral("0")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("0s")).valid);
    }

    void testEmptyIsInvalid()
    {
        QVERIFY(!parseDurationAndMessage(QString()).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("   ")).valid);
    }

    void testNonNumberIsInvalid()
    {
        QVERIFY(!parseDurationAndMessage(QStringLiteral("abc")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("5x")).valid);
    }

    void testTooLongIsInvalid()
    {
        // 999 days is the ceiling: one second more is rejected rather than stored.
        QVERIFY(!parseDurationAndMessage(QStringLiteral("23976:00:01")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("1438561m")).valid);
    }

    void testTooManyColonPartsIsInvalid()
    {
        QVERIFY(!parseDurationAndMessage(QStringLiteral("1:2:3:4")).valid);
    }

    void testMaxDurationBoundary()
    {
        // 999 days, spelled as 23976 hours, is the maximum accepted duration.
        const Duration duration = parseDurationAndMessage(QStringLiteral("23976:00:00"));
        QVERIFY(duration.valid);
        QCOMPARE(duration.seconds, maxDurationSeconds);
        QCOMPARE(maxDurationSeconds, 999 * 24 * 60 * 60);
    }

    void testEmptyColonPartsRejected()
    {
        QVERIFY(!parseDurationAndMessage(QStringLiteral("::")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("5:")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral(":30")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("1::30")).valid);
    }

    void testColonComponentsMustBeInRange()
    {
        // Trailing components are minutes/seconds and must be < 60
        QVERIFY(!parseDurationAndMessage(QStringLiteral("0:99")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("1:60")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("1:2:60")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("1:60:00")).valid);

        // Only the total is capped, so a large leading unit is fine up to maxDurationSeconds
        const Duration hour = parseDurationAndMessage(QStringLiteral("60:00"));
        QVERIFY(hour.valid);
        QCOMPARE(hour.seconds, 3600);
        QVERIFY(parseDurationAndMessage(QStringLiteral("1:59")).valid);
    }

    void testNegativeColonComponentIsInvalid()
    {
        QVERIFY(!parseDurationAndMessage(QStringLiteral("1:-30")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("-1:30")).valid);
    }

    void testHugeFractionIsInvalid()
    {
        // Must be range-checked in the double domain before qRound64, which is undefined
        // out of range and must not be reached.
        QVERIFY(!parseDurationAndMessage(QStringLiteral("1.0e300")).valid);
        QVERIFY(!parseDurationAndMessage(QStringLiteral("1.0e300h")).valid);
    }
};

QTEST_GUILESS_MAIN(RemindmeTimeTest)

#include "remindmetimetest.moc"
