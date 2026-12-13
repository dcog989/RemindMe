#include "remindmeadaptor.h"

#include <QDBusMetaType>
#include <QDateTime>
#include <QStringList>

#include <KFormat>
#include <KLocalizedString>

#include <optional>

#include "remindmeengine.h"
#include "remindmetime.h"
#include "remindmeui.h"

namespace
{
// Keep in sync with the X-Plasma-Runner-Syntaxes hints in data/plasma-runner-remindme.desktop,
// which spell these same trigger words but cannot share this list.
const QStringList s_triggerWords{QStringLiteral("remindme"), QStringLiteral("rme")};

// The "cancel" command word; the term after it, past any whitespace, is the id or message.
const QString s_cancelCommandWord{QStringLiteral("cancel")};

// The action id offered by Actions() and dispatched by Run(); one spelling for both.
const QString s_cancelActionId{QStringLiteral("cancel")};

// Match-id tags: Run() dispatches on them and the builders prepend them. Sharing the constants
// keeps parsing and construction from drifting apart. Each prefix carries its delimiter so an id
// can only be read as the kind of row it was built as.
const QString s_createPrefix{QStringLiteral("create:")};
const QString s_timerPrefix{QStringLiteral("timer:")};
const QString s_cancelMessagePrefix{QStringLiteral("cancelmsg:")};
const QString s_cancelPrefix{QStringLiteral("cancel:")};
// The "rme list" row shown when no timer is active: running it still opens the overview, which
// then says there are none.
const QString s_listPrefix{QStringLiteral("list")};

// KRunner::QueryMatch::CategoryRelevance::Highest. The DBus API carries the raw int.
constexpr int categoryRelevanceHighest = 100;

// Match relevance (0..1), KRunner's own ordering within one category: higher sorts first, so the
// actionable create/cancel results rank above the list and usage hints, and error/no-result
// matches sink to the bottom.
constexpr qreal relevanceCreate = 0.9;
constexpr qreal relevanceCancel = 0.8;
constexpr qreal relevanceList = 0.7;
constexpr qreal relevanceUsage = 0.6;
constexpr qreal relevanceInfo = 0.4;

// Builds a match carrying the fields every reminder match shares, so a new common field only has
// to be added here. Callers layer on any per-match properties afterwards.
RemoteMatch makeMatch(const QString &id, const QString &text, qreal relevance)
{
    RemoteMatch match;
    match.id = id;
    match.text = text;
    match.iconName = QStringLiteral(REMINDME_APP_ID);
    match.categoryRelevance = categoryRelevanceHighest;
    match.relevance = relevance;
    match.properties.insert(QStringLiteral("actions"), QStringList());
    return match;
}

std::optional<QString> stripPrefix(const QString &value, const QString &prefix)
{
    if (!value.startsWith(prefix)) {
        return std::nullopt;
    }
    return value.mid(prefix.size());
}

std::optional<QString> termAfterTrigger(const QString &query)
{
    const QString trimmed = query.trimmed();
    for (const QString &trigger : s_triggerWords) {
        if (trimmed.compare(trigger, Qt::CaseInsensitive) == 0) {
            return QString();
        }
        if (trimmed.size() > trigger.size() && trimmed.startsWith(trigger, Qt::CaseInsensitive) && trimmed.at(trigger.size()).isSpace()) {
            return trimmed.mid(trigger.size()).trimmed();
        }
    }
    return std::nullopt;
}

// The canonical spelling of whichever trigger alias the user typed, so hints echo it instead of
// showing a word the user did not use.
QString canonicalTrigger(const QString &typed)
{
    for (const QString &candidate : s_triggerWords) {
        if (candidate.compare(typed, Qt::CaseInsensitive) == 0) {
            return candidate;
        }
    }
    return s_triggerWords.constFirst();
}

// The trigger word that starts a query (the term may follow it), in its canonical spelling.
QString typedTrigger(const QString &query)
{
    const QString trimmed = query.trimmed();
    qsizetype end = 0;
    while (end < trimmed.size() && !trimmed.at(end).isSpace()) {
        ++end;
    }
    return canonicalTrigger(trimmed.left(end));
}
}

RemindmeAdaptor::RemindmeAdaptor(RemindmeEngine *engine)
    : QDBusAbstractAdaptor(engine)
    , m_engine(engine)
{
    // Register the wire types before the engine object is registered on the bus; without these
    // QDBusAbstractAdaptor cannot derive the signatures and silently drops Match()/Actions().
    qDBusRegisterMetaType<RemoteMatch>();
    qDBusRegisterMetaType<RemoteMatches>();
    qDBusRegisterMetaType<RemoteAction>();
    qDBusRegisterMetaType<RemoteActions>();
}

RemoteMatches RemindmeAdaptor::Match(const QString &query)
{
    RemoteMatches matches;

    const std::optional<QString> term = termAfterTrigger(query);
    if (!term.has_value()) {
        return matches;
    }
    // Passed to every builder so all hints name the alias the user typed.
    const QString trigger = typedTrigger(query);

    if (term->isEmpty()) {
        // Bare trigger behaves like "rme list" (its first row opens the timers window), with the
        // syntax hints kept below it.
        addListMatches(matches, trigger);
        addUsageMatches(matches, trigger);
        return matches;
    }
    if (term->compare(s_listPrefix, Qt::CaseInsensitive) == 0) {
        addListMatches(matches, trigger);
        return matches;
    }
    if (term->compare(s_cancelCommandWord, Qt::CaseInsensitive) == 0) {
        addCancelMatches(matches, QString(), trigger);
        return matches;
    }
    // Any whitespace after the word, like the split after the trigger above: a tab or a pasted
    // no-break space must still read as the cancel command, not fall through to the create branch.
    if (term->size() > s_cancelCommandWord.size() && term->startsWith(s_cancelCommandWord, Qt::CaseInsensitive)
        && term->at(s_cancelCommandWord.size()).isSpace()) {
        addCancelMatches(matches, term->mid(s_cancelCommandWord.size()).trimmed(), trigger);
        return matches;
    }

    addCreateMatch(matches, *term);
    return matches;
}

RemoteActions RemindmeAdaptor::Actions()
{
    return {RemoteAction{.id = s_cancelActionId, .text = i18n("Cancel timer"), .iconName = QString::fromLatin1(Remindme::cancelActionIconName)}};
}

void RemindmeAdaptor::Run(const QString &matchId, const QString &actionId)
{
    // The activation token is single-use: consume it up front so a stale token cannot leak into
    // a later Run(). KRunner calls SetActivationToken immediately before the Run it applies to.
    const QString activationToken = m_activationToken;
    m_activationToken.clear();

    // Whether this activation opens the reminder overview, which needs the token to take focus.
    bool opensReminders = false;

    if (const std::optional<QString> rest = stripPrefix(matchId, s_createPrefix)) {
        // A create row offers no action (see makeMatch); if one arrives anyway, ignoring it beats
        // creating the timer under an action the row never offered.
        if (!actionId.isEmpty()) {
            return;
        }
        const Remindme::Duration duration = Remindme::parseDurationAndMessage(*rest);
        if (duration.valid) {
            m_engine->create(duration.seconds, duration.message);
        }
    } else if (const std::optional<QString> rest = stripPrefix(matchId, s_timerPrefix)) {
        // A listed timer opens the reminder overview, which shows every waiting timer; its
        // "cancel" action cancels just that one.
        bool idOk = false;
        const int timerId = rest->toInt(&idOk);
        if (!idOk) {
            return;
        }
        if (actionId == s_cancelActionId) {
            m_engine->cancel(timerId);
        } else {
            opensReminders = true;
        }
    } else if (matchId == s_listPrefix) {
        // "rme list" with nothing active still opens the overview, so it can say there are none.
        opensReminders = true;
    } else if (const std::optional<QString> rest = stripPrefix(matchId, s_cancelMessagePrefix)) {
        m_engine->cancelByMessage(*rest);
    } else if (const std::optional<QString> rest = stripPrefix(matchId, s_cancelPrefix)) {
        bool idOk = false;
        const int timerId = rest->toInt(&idOk);
        if (idOk) {
            m_engine->cancel(timerId);
        }
    }

    if (!opensReminders) {
        return;
    }
    // KRunner hands us a Wayland activation token (SetActivationToken) so the reminder window can
    // take focus. Qt's QWindow::requestActivate(), reached via the dialog's activateWindow(),
    // consumes XDG_ACTIVATION_TOKEN from the environment, so set it before show() synchronously
    // opens the window.
    if (!activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toUtf8());
    }
    m_engine->showReminders();
    // The token is single-use. Clear the variable once the window has been shown (Qt reads and
    // unsets it during that synchronous call), so a later activation cannot pick up a spent token
    // and fail to focus.
    qunsetenv("XDG_ACTIVATION_TOKEN");
}

void RemindmeAdaptor::Teardown()
{
}

void RemindmeAdaptor::SetActivationToken(const QString &token)
{
    m_activationToken = token;
}

QVariantMap RemindmeAdaptor::Config()
{
    // DBus2 runners receive trigger words through Config() rather than AbstractRunner helpers.
    return {{QStringLiteral("TriggerWords"), s_triggerWords}};
}

void RemindmeAdaptor::addUsageMatches(RemoteMatches &matches, const QString &trigger) const
{
    // Command forms after the trigger word. The trigger is prepended per hint so both aliases
    // ("remindme" and "rme") see the syntax in their own spelling.
    struct Usage {
        QString command;
        QString description;
    };
    const QList<Usage> usages = {
        {.command = QStringLiteral("<duration> [<message>]"), .description = i18n("Create and manage timers.")},
        {.command = QStringLiteral("list"), .description = i18n("List timers")},
        {.command = QStringLiteral("cancel <id>"), .description = i18n("Cancel timers with given id")},
        {.command = QStringLiteral("cancel <message>"), .description = i18n("Cancel all timers matching given message")},
    };

    // The hint echoes the canonical spelling of whichever trigger alias the user typed.
    int index = 0;
    for (const Usage &usage : usages) {
        RemoteMatch match = makeMatch(QStringLiteral("usage%1").arg(index++), trigger + QLatin1Char(' ') + usage.command, relevanceUsage);
        match.properties.insert(QStringLiteral("subtext"), usage.description);
        matches.append(match);
    }
}

void RemindmeAdaptor::addCreateMatch(RemoteMatches &matches, const QString &term) const
{
    const Remindme::Duration duration = Remindme::parseDurationAndMessage(term);
    if (!duration.valid) {
        // Rows without the "multiline" property are rendered as plain text by KRunner, so the term
        // must stay unescaped or the user reads HTML entities; the multiline rows below escape.
        addSimpleMatch(matches, i18n("Invalid: %1", term), i18n("Use e.g. 5, 20s, 4h, or 1:30 (min:s)"));
        return;
    }
    if (m_engine->isFull()) {
        addSimpleMatch(matches, i18n("Too many timers"), i18n("Cancel or dismiss one first"));
        return;
    }

    // The engine's clock, not the wall clock, so the previewed time is the stored deadline.
    const QDateTime deadline = QDateTime::fromMSecsSinceEpoch(m_engine->nowMs() + static_cast<qint64>(duration.seconds) * 1000);
    // Hide seconds only when hours are displayed, folding them into the minutes (nearest);
    // formatSpelloutDuration otherwise silently drops them. Below an hour it shows them.
    const qint64 durationMs = static_cast<qint64>(duration.seconds) * 1000;
    const QString durationText = duration.seconds >= 3600 ? KFormat().formatSpelloutDuration(static_cast<qint64>((duration.seconds + 30) / 60) * 60 * 1000)
                                                          : KFormat().formatSpelloutDuration(durationMs);
    QString text = i18n("Set timer for %1", durationText).toHtmlEscaped();
    text += QStringLiteral("<br>") + i18n("Reminder %1", Remindme::formatReminderTime(deadline, false)).toHtmlEscaped();
    if (!duration.message.isEmpty()) {
        text += QStringLiteral("<br>") + duration.message.toHtmlEscaped();
    }

    // The whole term is encoded in the id so Run() can re-parse it without keeping match state.
    RemoteMatch match = makeMatch(s_createPrefix + term, text, relevanceCreate);
    match.properties.insert(QStringLiteral("multiline"), true);
    matches.append(match);
}

void RemindmeAdaptor::addListMatches(RemoteMatches &matches, const QString &trigger) const
{
    const QList<Remindme::TimerInfo> timers = m_engine->list();
    if (timers.isEmpty() && !m_engine->hasPendingAlarms()) {
        // Activation still opens the overview window, which then reports that nothing is active.
        // Ranked with the timer rows so a bare trigger's first result is this one, not a hint.
        RemoteMatch match = makeMatch(s_listPrefix, i18n("No active timers."), relevanceList);
        match.properties.insert(QStringLiteral("subtext"), i18n("Use %1 with a duration to start one", trigger));
        matches.append(match);
        return;
    }

    for (const Remindme::TimerInfo &timer : timers) {
        // All details go in the text line so they are visible regardless of row selection state;
        // the id is included so that "rme cancel <id>" can target a specific timer.
        RemoteMatch match = makeMatch(s_timerPrefix + QString::number(timer.id), timerText(timer), relevanceList);
        match.properties.insert(QStringLiteral("multiline"), true);
        match.properties.insert(QStringLiteral("actions"), QStringList{s_cancelActionId});
        matches.append(match);
    }
    addPendingAlarmMatches(matches);
}

void RemindmeAdaptor::addCancelMatches(RemoteMatches &matches, const QString &target, const QString &trigger) const
{
    if (target.isEmpty()) {
        // "rme cancel" with no target: list every active timer so the user can pick one to cancel
        const QList<Remindme::TimerInfo> timers = m_engine->list();
        if (timers.isEmpty() && !m_engine->hasPendingAlarms()) {
            addSimpleMatch(matches, i18n("No timers"), i18n("There are no timers to cancel"));
            return;
        }
        for (const Remindme::TimerInfo &timer : timers) {
            addCancelTimerMatch(matches, timer);
        }
        addPendingAlarmMatches(matches);
        return;
    }

    // Accept a leading "#" as an id marker, matching how ids are shown in "rme list". The marker
    // means the term is an id, so a non-numeric "#foo" is reported as a missing id rather than
    // matched as message text with the "#" silently stripped.
    const bool idMarker = target.startsWith(QLatin1Char('#'));
    const QString idString = idMarker ? target.mid(1) : target;
    // Parse through the locale, matching the duration parser, so the native digits a user typed
    // for the duration can also address its id.
    const std::optional<int> id = Remindme::parseLocaleInt(idString);

    if (id && m_engine->contains(*id)) {
        matches.append(makeMatch(s_cancelPrefix + QString::number(*id), i18n("Cancel timer #%1", idString), relevanceCancel));
    } else if (id || idMarker) {
        // The id names no active timer, or a "#" prefix pins the term as an id and a non-numeric
        // remainder is not a valid one. Either way it is reported as a missing id, never silently
        // accepted as a no-op cancellation.
        addSimpleMatch(matches, i18n("No timer with id %1", idString), i18n("Use %1 list to see timers", trigger));
    } else {
        // The term is a message substring; validate it matches before offering, like the id path,
        // so the result is never a no-op. Both the offer and the actual cancellation use the same
        // case-insensitive match through the engine.
        if (m_engine->findTimersByMessage(target).isEmpty()) {
            addSimpleMatch(matches, i18n("No timer matching \"%1\"", target), i18n("Use %1 list to see timers", trigger));
            return;
        }
        // Like the hints above, this row is plain text, so the term is shown literally and must not
        // be escaped (see the "Invalid:" text in addCreateMatch).
        matches.append(makeMatch(s_cancelMessagePrefix + target, i18n("Cancel all timers matching \"%1\"", target), relevanceCancel));
    }
}

void RemindmeAdaptor::addCancelTimerMatch(RemoteMatches &matches, const Remindme::TimerInfo &timer) const
{
    RemoteMatch match = makeMatch(s_cancelPrefix + QString::number(timer.id), timerText(timer), relevanceCancel);
    match.properties.insert(QStringLiteral("subtext"), i18n("Cancel this timer"));
    match.properties.insert(QStringLiteral("multiline"), true);
    matches.append(match);
}

void RemindmeAdaptor::addPendingAlarmMatches(RemoteMatches &matches) const
{
    // A fired alarm is not active, but it is still stored and holds one of the maxTimers slots
    // until it is snoozed or dismissed. Cancel is the only thing to do with it, so the row carries
    // that id and selecting it acknowledges the alarm.
    for (const Remindme::TimerInfo &timer : m_engine->pendingAlarms()) {
        RemoteMatch match = makeMatch(s_cancelPrefix + QString::number(timer.id), ringingText(timer), relevanceCancel);
        match.properties.insert(QStringLiteral("subtext"), i18n("Alarm ringing — select to dismiss"));
        match.properties.insert(QStringLiteral("multiline"), true);
        matches.append(match);
    }
}

void RemindmeAdaptor::addSimpleMatch(RemoteMatches &matches, const QString &text, const QString &subtext) const
{
    RemoteMatch match = makeMatch(QString(), text, relevanceInfo);
    match.properties.insert(QStringLiteral("subtext"), subtext);
    matches.append(match);
}

QString RemindmeAdaptor::timerText(const Remindme::TimerInfo &timer) const
{
    // The id and reminder time share the first line; the message goes on its own line so long
    // text does not truncate the row. krunner renders the <br> as rich text (multiline).
    const QString reminderTime = Remindme::formatReminderTime(QDateTime::fromMSecsSinceEpoch(timer.deadline));
    QString text = i18n("#%1 %2", timer.id, reminderTime);
    if (!timer.message.isEmpty()) {
        text += QStringLiteral("<br>") + timer.message.toHtmlEscaped();
    }
    return text;
}

QString RemindmeAdaptor::ringingText(const Remindme::TimerInfo &timer) const
{
    // No due time: the deadline has passed, and the row is an alarm to acknowledge, not a timer
    // that still waits. The "#id" shape stays for users who cancel by id.
    QString text = i18n("Ringing: #%1", timer.id);
    if (!timer.message.isEmpty()) {
        text += QStringLiteral("<br>") + timer.message.toHtmlEscaped();
    }
    return text;
}
