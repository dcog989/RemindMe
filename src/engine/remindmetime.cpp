#include "remindmetime.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QLocale>
#include <QtMath>

#include <KFormat>
#include <KLocalizedString>

#include <algorithm>

namespace Remindme
{
std::optional<int> parseLocaleInt(const QString &text)
{
    QLocale locale;
    locale.setNumberOptions(QLocale::RejectGroupSeparator);
    bool ok = false;
    const int value = locale.toInt(text, &ok);
    if (!ok) {
        return std::nullopt;
    }
    return value;
}

namespace
{
// Parses a well-formed grouped integer ("1.500" in de_DE, "1,234" in en_GB) as a whole number.
// The leading-zero guard keeps "0.500" / "0,500" a fraction or a malformed group, never a 500.
std::optional<qint64> parseGroupedNumber(const QString &numberPart, qint64 multiplier)
{
    const QLocale locale;
    const QString groupSeparator = locale.groupSeparator();
    if (numberPart.startsWith(QLatin1Char('0')) && numberPart.size() > 1
        && (numberPart.at(1) == QLatin1Char('.') || (!groupSeparator.isEmpty() && groupSeparator.startsWith(numberPart.at(1))))) {
        return std::nullopt;
    }
    bool ok = false;
    const int value = locale.toInt(numberPart, &ok);
    if (!ok) {
        return std::nullopt;
    }
    return static_cast<qint64>(value) * multiplier;
}

// Parses numberPart as a whole number (e.g. "5" or a locale-grouped "1.500") or, when it carries
// the locale's decimal separator with the ASCII dot accepted as an alias, a fraction ("0.5"),
// scaled by multiplier. Returns the scaled seconds, or nullopt when numberPart is not a number in
// any form.
std::optional<qint64> parseNumberPart(const QString &numberPart, qint64 multiplier)
{
    if (const std::optional<int> number = parseLocaleInt(numberPart)) {
        return static_cast<qint64>(*number) * multiplier;
    }
    if (const std::optional<qint64> grouped = parseGroupedNumber(numberPart, multiplier)) {
        return grouped;
    }
    const QLocale locale;
    const QString decimalPoint = locale.decimalPoint();
    QString fractionPart = numberPart;
    if (decimalPoint != QLatin1String(".")) {
        fractionPart.replace(QLatin1Char('.'), decimalPoint);
    }
    if (!fractionPart.contains(decimalPoint)) {
        return std::nullopt;
    }
    bool fractionOk = false;
    const double value = locale.toDouble(fractionPart, &fractionOk);
    const double seconds = value * multiplier;
    // Range-check in the double domain before rounding: qRound64 on a huge (or NaN or infinite)
    // value is undefined, so out-of-range input must never reach the cast.
    if (!fractionOk || seconds <= 0.0 || seconds > static_cast<double>(maxDurationSeconds) + 0.5) {
        return std::nullopt;
    }
    return qRound64(seconds);
}
}

Duration parseDurationAndMessage(const QString &input)
{
    Duration result;
    if (input.isEmpty()) {
        return result;
    }

    const int firstSpace = input.indexOf(QLatin1Char(' '));
    const int timeTokenLength = firstSpace == -1 ? input.size() : firstSpace;
    const QString timeToken = input.left(timeTokenLength);
    const QString message = input.mid(timeTokenLength).trimmed();

    // Range-checks a candidate and stores it in result, so a computed duration is
    // validated exactly once instead of being checked here and again on assignment.
    const auto setSecondsIfValid = [&result](qint64 computed) {
        if (computed > 0 && computed <= maxDurationSeconds) {
            result.seconds = static_cast<int>(computed);
            result.valid = true;
        }
    };

    if (timeToken.contains(QLatin1Char(':'))) {
        const QStringList parts = timeToken.split(QLatin1Char(':'));
        if (parts.size() == 2 || parts.size() == 3) {
            QList<int> values;
            bool ok = true;
            for (const QString &part : parts) {
                const std::optional<int> value = parseLocaleInt(part);
                // Reject empty or negative components, so "1:-30" cannot borrow from the leading unit.
                if (!value || *value < 0) {
                    ok = false;
                    break;
                }
                values.append(*value);
            }
            // Everything after the leading unit is minutes/seconds and must be < 60, so "0:99"
            // is rejected instead of being read as 99 seconds.
            for (int i = 1; ok && i < values.size(); ++i) {
                if (values.at(i) >= 60) {
                    ok = false;
                }
            }
            if (ok) {
                // Base-60 Horner: [m,s] -> m*60+s, [h,m,s] -> h*3600+m*60+s.
                qint64 computed = 0;
                for (const int value : values) {
                    computed = computed * 60 + value;
                }
                setSecondsIfValid(computed);
            }
        }
    } else {
        // A trailing s/m/h picks the unit; any other token is minutes (bare number or fraction)
        const QChar unit = timeToken.size() > 1 ? timeToken.at(timeToken.size() - 1).toLower() : QChar();
        const bool hasUnit = unit == QLatin1Char('s') || unit == QLatin1Char('m') || unit == QLatin1Char('h');
        qint64 multiplier = 60;
        if (unit == QLatin1Char('s')) {
            multiplier = 1;
        } else if (unit == QLatin1Char('h')) {
            multiplier = 3600;
        }
        const QString numberPart = hasUnit ? timeToken.left(timeToken.size() - 1) : timeToken;

        // Integer or fractional form, e.g. "5", "20s", "0.5h"
        if (const std::optional<qint64> seconds = parseNumberPart(numberPart, multiplier)) {
            setSecondsIfValid(*seconds);
        }
    }

    if (result.valid) {
        // Bounded where the text enters: the state file, the KRunner rows and the alarm window all
        // carry this string, and none of them wants a pasted document.
        result.message = message.left(maxMessageLength);
    }
    return result;
}

QString formatReminderTime(const QDateTime &deadline, bool capitalizeDay)
{
    const QDate today = QDate::currentDate();
    const QString time = QLocale().toString(deadline.time(), QLocale::ShortFormat);
    if (deadline.date() == today) {
        return capitalizeDay ? i18n("Today at %1", time) : i18n("today at %1", time);
    }
    if (deadline.date() == today.addDays(1)) {
        return capitalizeDay ? i18n("Tomorrow at %1", time) : i18n("tomorrow at %1", time);
    }
    return i18n("%1 at %2", QLocale().toString(deadline.date(), QLocale::ShortFormat), time);
}

namespace
{
constexpr qint64 countdownSecondMs = 1000;
constexpr qint64 countdownMinuteMs = 60 * countdownSecondMs;
constexpr qint64 countdownHourMs = 60 * countdownMinuteMs;
constexpr qint64 countdownDayMs = 24 * countdownHourMs;
// The finer unit stops being shown once the leading one is two digits wide, so the countdown never
// redraws for a difference too small to read at that distance: seconds go from ten minutes up,
// hours from ten days up ("9 days and 23 hours", then "10 days").
constexpr qint64 countdownSecondsShownBelowMs = 10 * countdownMinuteMs;
constexpr qint64 countdownHoursShownBelowMs = 10 * countdownDayMs;

// The unit the countdown text floors to at this distance, shared by the wording and the tick so the
// two cannot disagree about when the text changes.
qint64 countdownUnitMs(qint64 remainingMs)
{
    if (remainingMs >= countdownHoursShownBelowMs) {
        return countdownDayMs;
    }
    if (remainingMs >= countdownSecondsShownBelowMs) {
        return countdownMinuteMs;
    }
    return countdownSecondMs;
}
}

QString formatRemainingTime(qint64 remainingMs)
{
    const qint64 remaining = std::max<qint64>(remainingMs, 0);
    // KFormat only drops the smaller unit once the first is an hour, so floor to the unit that is
    // still meaningful first: the result is the shared wording ("10 days", "4 hours and 5 minutes"),
    // still pluralized and localized, without a unit nobody reads at that distance.
    const qint64 shown = remaining / countdownUnitMs(remaining) * countdownUnitMs(remaining);
    return KFormat().formatSpelloutDuration(static_cast<quint64>(shown));
}

int countdownTickMs(qint64 remainingMs)
{
    const qint64 remaining = std::max<qint64>(remainingMs, 0);
    // Past the deadline nothing changes again until the alarm takes the row away, so poll at the
    // second cadence rather than spin on a zero delay.
    if (remaining == 0) {
        return static_cast<int>(countdownSecondMs);
    }
    // Land on the moment the displayed text changes rather than on a cadence started at open, so
    // the text never skips or repeats a value when a tick runs late. The wording floors the
    // remaining time, so it changes 1 ms after the unit boundary; a tick on the boundary itself
    // would show the old value and then wait a whole unit (a minute of "10 minutes" at the
    // ten-minute threshold).
    const qint64 unitMs = countdownUnitMs(remaining);
    return static_cast<int>(remaining % unitMs + 1);
}

} // namespace Remindme
