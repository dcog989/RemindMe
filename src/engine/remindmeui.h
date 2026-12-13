#pragma once

#include <QFrame>
#include <QScrollArea>
#include <QString>

// The look both RemindMe windows share: sizes, padding, the cancel icon, the scrolling container and
// message formatting. Anything the alarm window, the timer overview and the runner's action list
// must agree on lives here, so no window can drift away from the others.

namespace Remindme
{
// Window widths: the reminder overview floors at dialogMinWidth so its rows never look cramped,
// while the alarm window sizes to its own content, since one word plus its buttons would otherwise
// sit beside a blank column. Both cap at dialogMaxWidth, and long content caps the height at a share
// of the screen.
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

// The scrolling container both windows put their text in. No frame: the window padding already
// separates the text from the edge, and a theme-drawn line inside it would pull a scroll bar off the
// edge the user drags it along. Never a horizontal bar: content that does not fit is clipped, and
// the whole text stays in its tooltip.
inline QScrollArea *makeScrollArea(QWidget *content, QWidget *parent)
{
    auto *scroll = new QScrollArea(parent);
    scroll->setWidgetResizable(true);
    scroll->setWidget(content);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    return scroll;
}
}
