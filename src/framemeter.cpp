// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "framemeter.h"

#include <QQuickWindow>

FrameMeter::FrameMeter(QObject *parent)
    : QObject(parent)
{
}

void FrameMeter::setWindow(QQuickWindow *window)
{
    // frameSwapped comes from the render thread: queue it to this thread
    connect(window, &QQuickWindow::frameSwapped, this, &FrameMeter::frame, Qt::QueuedConnection);
}

void FrameMeter::setRunning(bool running)
{
    if (running != m_running) {
        m_running = running;
        m_last.invalidate();
        emit runningChanged();
    }
}

void FrameMeter::reset()
{
    m_last.invalidate();
    m_second.invalidate();
    m_inSecond = 0;
    m_fps = 0;
    m_worst = 0;
    m_slow = 0;
    m_frames = 0;
    emit measured();
}

void FrameMeter::frame()
{
    if (!m_running)
        return;
    if (m_last.isValid()) {
        const qint64 gap = m_last.restart();
        // A pause longer than half a second is the list standing still, not a slow frame
        if (gap < 500) {
            ++m_frames;
            if (gap > m_worst)
                m_worst = int(gap);
            if (gap > 33)
                ++m_slow;
        }
    } else {
        m_last.start();
    }
    if (!m_second.isValid())
        m_second.start();
    ++m_inSecond;
    if (m_second.elapsed() >= 1000) {
        m_fps = int(m_inSecond * 1000 / m_second.restart());
        m_inSecond = 0;
    }
    emit measured();
}
