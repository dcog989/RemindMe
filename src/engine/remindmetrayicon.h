#pragma once

#include <QObject>
#include <QSystemTrayIcon>
#include <QTimer>

class RemindmeEngine;

// Tray icon that exists only while reminders are waiting: clicking it opens the same overview
// "rme list" shows, and its tooltip names the next deadline plus the time left. It holds no state
// of its own; the engine's timer set is the only source of truth.
class RemindmeTrayIcon : public QObject
{
    Q_OBJECT

public:
    explicit RemindmeTrayIcon(RemindmeEngine &engine, QObject *parent = nullptr);

private:
    void refresh();

    RemindmeEngine &m_engine;
    QSystemTrayIcon m_icon;
    // Single-shot, armed for the next countdown change only while timers wait: no polling.
    QTimer m_tick;
};
