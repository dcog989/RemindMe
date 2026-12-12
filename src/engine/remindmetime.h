#pragma once

#include <QDateTime>
#include <QString>

#include <optional>

namespace Remindme
{
constexpr int maxDurationSeconds = 99 * 3600 + 59 * 60 + 59;

// Longest reminder text kept from the query. A longer one is cut where it is parsed, so a pasted
// document cannot bloat the state file or every KRunner row that renders the message.
constexpr int maxMessageLength = 1000;

struct Duration {
    int seconds = 0;
    QString message;
    bool valid = false;
};

// Parses text as one whole number through the system locale, so native digits work, while
// rejecting group separators: "1,234" is not 1234 here. Returns nullopt when text is not a
// complete number. The duration parser accepts well-formed grouping in its own number path.
std::optional<int> parseLocaleInt(const QString &text);

Duration parseDurationAndMessage(const QString &input);

// Formats a timer deadline for display, shared by the KRunner list rows and the alarm window so
// their wording cannot drift: "Today at 14:30" / "tomorrow at 14:30" / "12.03.2026 at 14:30".
// capitalizeDay picks the row wording (true) or the sentence wording inside the window (false).
QString formatReminderTime(const QDateTime &deadline, bool capitalizeDay = true);

// Countdown wording shared by the tray tooltip and the overview window: "7 minutes and 23
// seconds". From ten minutes up the seconds are dropped ("23 minutes", "1 hour and 59 minutes"),
// because they would redraw the text every second without adding anything for a long wait.
// Negative values read as zero.
QString formatRemainingTime(qint64 remainingMs);

// Delay until that countdown text next changes: the next whole second below ten minutes, the next
// whole minute above it. Both countdown views arm one single-shot timer with this instead of
// polling, so a waiting timer costs one wakeup per second (or minute) and nothing in between.
int countdownTickMs(qint64 remainingMs);
}
