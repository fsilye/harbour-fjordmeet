// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "callmeter.h"
#include "meterformat.h"
#include "ocs.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QThread>
#include <unistd.h>

namespace {
const int SampleMs = 2000;
}

CallMeter::CallMeter(QObject *parent)
    : QObject(parent)
{
    m_cores = qMax(1, QThread::idealThreadCount());
    const long ticks = sysconf(_SC_CLK_TCK);
    if (ticks > 0)
        m_ticksPerSecond = ticks;
    m_timer.setInterval(SampleMs);
    connect(&m_timer, &QTimer::timeout, this, &CallMeter::sample);
}

QString CallMeter::readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromLatin1(file.readAll());
}

int CallMeter::readBattery()
{
    const QString text = readFile(QStringLiteral("/sys/class/power_supply/battery/capacity")).trimmed();
    bool ok = false;
    const int value = text.toInt(&ok);
    return ok ? value : -1;
}

void CallMeter::setRunning(bool running)
{
    if (running == this->running())
        return;
    if (running) {
        if (!m_started.isValid())
            m_started = QDateTime::currentDateTime();
        if (m_batteryStart < 0)
            m_batteryStart = readBattery();
        m_clock.start();
        sample();
        m_timer.start();
    } else {
        sample();
        m_runMs += m_clock.elapsed();
        m_timer.stop();
        m_lastProcess = -1;
        m_lastSystem = qMakePair(qint64(-1), qint64(-1));
        m_lastNet.clear();
    }
    emit runningChanged();
    emit measured();
}

int CallMeter::seconds() const
{
    return int((m_runMs + (running() ? m_clock.elapsed() : 0)) / 1000);
}

double CallMeter::appCpuAverage() const { return m_samples > 0 ? m_appCpuSum / m_samples : 0; }
double CallMeter::phoneCpuAverage() const { return m_samples > 0 ? m_phoneCpuSum / m_samples : 0; }

void CallMeter::reset()
{
    const bool wasRunning = running();
    m_timer.stop();
    m_runMs = 0;
    m_lastSampleMs = 0;
    m_started = QDateTime();
    m_lastProcess = -1;
    m_lastSystem = qMakePair(qint64(-1), qint64(-1));
    m_lastNet.clear();
    m_appCpu = m_phoneCpu = m_appCpuSum = m_phoneCpuSum = 0;
    m_samples = 0;
    m_memoryKb = m_memoryPeakKb = 0;
    m_receiveKbps = m_sendKbps = 0;
    m_received = m_sent = 0;
    m_interface.clear();
    m_batteryStart = m_batteryNow = -1;
    if (wasRunning) {
        emit runningChanged();
        setRunning(true);
    }
    emit measured();
}

void CallMeter::sample()
{
    const qint64 now = m_clock.isValid() ? m_runMs + m_clock.elapsed() : 0;
    const qint64 elapsedMs = now - m_lastSampleMs;
    m_lastSampleMs = now;

    const qint64 process = MeterFormat::processTicks(readFile(QStringLiteral("/proc/self/stat")));
    const QPair<qint64, qint64> system = MeterFormat::systemTicks(readFile(QStringLiteral("/proc/stat")));
    const auto net = MeterFormat::netBytes(readFile(QStringLiteral("/proc/net/dev")));
    bool counted = false;
    if (m_lastProcess >= 0 && process >= 0 && elapsedMs > 0) {
        m_appCpu = 100.0 * double(process - m_lastProcess) / m_ticksPerSecond / (elapsedMs / 1000.0);
        counted = true;
    }
    if (m_lastSystem.second >= 0 && system.second > m_lastSystem.second) {
        m_phoneCpu = 100.0 * double(system.first - m_lastSystem.first) / double(system.second - m_lastSystem.second);
    }
    if (counted) {
        m_appCpuSum += m_appCpu;
        m_phoneCpuSum += m_phoneCpu;
        ++m_samples;
    }
    m_lastProcess = process;
    m_lastSystem = system;

    if (!m_lastNet.isEmpty() && elapsedMs > 0) {
        // The interface with the most traffic since the last sample
        QString busiest;
        qint64 most = -1, rx = 0, tx = 0;
        for (auto it = net.constBegin(); it != net.constEnd(); ++it) {
            if (!m_lastNet.contains(it.key()))
                continue;
            const qint64 r = qMax(qint64(0), it.value().first - m_lastNet.value(it.key()).first);
            const qint64 t = qMax(qint64(0), it.value().second - m_lastNet.value(it.key()).second);
            if (r + t > most) {
                most = r + t;
                busiest = it.key();
                rx = r;
                tx = t;
            }
        }
        if (most > 0) {
            m_interface = busiest;
            m_receiveKbps = rx * 8.0 / elapsedMs;   // bits per ms = kbit/s
            m_sendKbps = tx * 8.0 / elapsedMs;
            m_received += rx;
            m_sent += tx;
        } else {
            m_receiveKbps = m_sendKbps = 0;
        }
    }
    m_lastNet = net;

    const qint64 rss = MeterFormat::residentKb(readFile(QStringLiteral("/proc/self/status")));
    if (rss >= 0) {
        m_memoryKb = rss;
        m_memoryPeakKb = qMax(m_memoryPeakKb, rss);
    }
    m_batteryNow = readBattery();
    emit measured();
}

void CallMeter::checkServer(const QString &token)
{
    QVariantMap params;
    params.insert(QStringLiteral("token"), token);
    Ocs::send(this, "GET", Ocs::spreed(QStringLiteral("v3/signaling/settings")), params,
              [this](int status, const QJsonValue &data, const QString &) {
        if (!Ocs::ok(status))
            return;
        const QJsonObject settings = data.toObject();
        m_signalingMode = settings.value(QStringLiteral("server")).toString().isEmpty()
                ? QStringLiteral("internal") : QStringLiteral("external");
        m_stun = settings.value(QStringLiteral("stunservers")).toArray().size();
        m_turn = settings.value(QStringLiteral("turnservers")).toArray().size();
        emit serverChecked();
    });
}

QString CallMeter::report(const QString &notes) const
{
    const int s = seconds();
    QStringList lines;
    lines << QStringLiteral("FjordMeet stop point 4, way A (web view)");
    lines << QStringLiteral("Started: %1").arg(m_started.isValid() ? m_started.toString(Qt::ISODate) : QStringLiteral("-"));
    lines << QStringLiteral("Duration: %1 min %2 s").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
    lines << QStringLiteral("Signaling: %1 (HPB: %2), STUN %3, TURN %4")
             .arg(m_signalingMode, m_signalingMode == QStringLiteral("external") ? QStringLiteral("yes")
                                   : m_signalingMode == QStringLiteral("internal") ? QStringLiteral("no") : QStringLiteral("?"))
             .arg(m_stun).arg(m_turn);
    lines << QStringLiteral("App CPU: average %1 % of one core (now %2 %), %3 cores")
             .arg(appCpuAverage(), 0, 'f', 0).arg(m_appCpu, 0, 'f', 0).arg(m_cores);
    lines << QStringLiteral("Phone CPU: average %1 % (now %2 %)")
             .arg(phoneCpuAverage(), 0, 'f', 0).arg(m_phoneCpu, 0, 'f', 0);
    lines << QStringLiteral("Memory: %1 MB (peak %2 MB)").arg(memoryMb()).arg(memoryPeakMb());
    lines << QStringLiteral("Network (%1): received %2 MB, sent %3 MB; now %4 / %5 kbit/s")
             .arg(m_interface.isEmpty() ? QStringLiteral("-") : m_interface)
             .arg(receivedMb(), 0, 'f', 1).arg(sentMb(), 0, 'f', 1)
             .arg(m_receiveKbps, 0, 'f', 0).arg(m_sendKbps, 0, 'f', 0);
    if (s > 0) {
        lines << QStringLiteral("Average traffic: %1 kbit/s in, %2 kbit/s out")
                 .arg(m_received * 8.0 / 1000 / s, 0, 'f', 0).arg(m_sent * 8.0 / 1000 / s, 0, 'f', 0);
    }
    lines << QStringLiteral("Battery: %1 % -> %2 %")
             .arg(m_batteryStart < 0 ? QStringLiteral("?") : QString::number(m_batteryStart))
             .arg(m_batteryNow < 0 ? QStringLiteral("?") : QString::number(m_batteryNow));
    if (!notes.trimmed().isEmpty())
        lines << QStringLiteral("Notes: ") + notes.trimmed();
    return lines.join(QLatin1Char('\n'));
}
