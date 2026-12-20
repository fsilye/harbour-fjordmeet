// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_FRAMEMETER_H
#define FJORDMEET_FRAMEMETER_H

#include <QElapsedTimer>
#include <QObject>

class QQuickWindow;

// Measures how smoothly the window draws, for stop point 1: frames per
// second over the last second and the longest time between two frames
// since reset(). Only counts while running is true.
class FrameMeter : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(int fps READ fps NOTIFY measured)
    Q_PROPERTY(int worstMs READ worstMs NOTIFY measured)
    Q_PROPERTY(int slowFrames READ slowFrames NOTIFY measured)   // frames over 33 ms
    Q_PROPERTY(int frames READ frames NOTIFY measured)

public:
    explicit FrameMeter(QObject *parent = nullptr);
    void setWindow(QQuickWindow *window);

    bool running() const { return m_running; }
    void setRunning(bool running);
    int fps() const { return m_fps; }
    int worstMs() const { return m_worst; }
    int slowFrames() const { return m_slow; }
    int frames() const { return m_frames; }

    Q_INVOKABLE void reset();

signals:
    void runningChanged();
    void measured();

private:
    void frame();

    bool m_running = false;
    QElapsedTimer m_last;
    QElapsedTimer m_second;
    int m_inSecond = 0;
    int m_fps = 0;
    int m_worst = 0;
    int m_slow = 0;
    int m_frames = 0;
};

#endif
