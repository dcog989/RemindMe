#pragma once

#include <QString>

// The look both RemindMe windows share: sizes, padding, the cancel icon and message formatting.
// Anything the alarm window, the timer overview and the runner's action list must agree on lives
// here, so no window can drift away from the others.

namespace Remindme
{
// Size shared by the alarm window and the reminder overview: one width floor and cap, and a height
// cap as a share of the screen for long content, so the two windows cannot drift apart.
constexpr int dialogMinWidth = 480;
constexpr int dialogMaxWidth = 640;
constexpr int dialogMaxScreenHeightShare = 2;

// Padding inside both UI windows, roomier than the style's dialog margin so the content keeps a
// clear gap to the frame. Every dialog applies it to its top-level layout.
constexpr int dialogPadding = 16;

// Icon of the cancel action. KRunner's action list and the overview's Cancel button resolve the
// same theme name, so both show the same X (red in a theme that draws it as a negative action).
inline constexpr char cancelActionIconName[] = "dialog-close";

// Tooltip text for a message typed by the user: escaping alone leaves the result plain, so an "&"
// would show as "&amp;"; the <p> wrapper forces rich text.
inline QString messageToolTip(const QString &message)
{
    return QStringLiteral("<p>%1</p>").arg(message.toHtmlEscaped());
}
}
