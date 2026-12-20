// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_CALLMETER_H
#define FJORDMEET_CALLMETER_H

#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPair>
#include <QTimer>

// Measurements for stop point 4 (0.11): while a call runs in the web view,
// every 2 seconds the app's and the phone's CPU, the app's memory, the
// network traffic of the busiest interface and the battery; report() puts
// it all in a text to write down. checkServer() tells whether the server
// has a signaling server (HPB) and STUN/TURN servers. QML type FjordMeet
// 1.0 CallMeter.
class CallMeter : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(int seconds READ seconds NOTIFY measured)
    Q_PROPERTY(double appCpu READ appCpu NOTIFY measured)          // % of one core, last 2 s
    Q_PROPERTY(double appCpuAverage READ appCpuAverage NOTIFY measured)
    Q_PROPERTY(double phoneCpu READ phoneCpu NOTIFY measured)      // % of all cores, last 2 s
    Q_PROPERTY(double phoneCpuAverage READ phoneCpuAverage NOTIFY measured)
    Q_PROPERTY(int memoryMb READ memoryMb NOTIFY measured)
    Q_PROPERTY(int memoryPeakMb READ memoryPeakMb NOTIFY measured)
    Q_PROPERTY(QString interfaceName READ interfaceName NOTIFY measured)
    Q_PROPERTY(double receiveKbps READ receiveKbps NOTIFY measured)
    Q_PROPERTY(double sendKbps READ sendKbps NOTIFY measured)
    Q_PROPERTY(double receivedMb READ receivedMb NOTIFY measured)
    Q_PROPERTY(double sentMb READ sentMb NOTIFY measured)
    Q_PROPERTY(int batteryStart READ batteryStart NOTIFY measured)  // %, -1 unknown
    Q_PROPERTY(int batteryNow READ batteryNow NOTIFY measured)
    Q_PROPERTY(int cores READ cores CONSTANT)
    // From checkServer(): "unknown", "internal" or "external"; STUN and TURN servers
    Q_PROPERTY(QString signalingMode READ signalingMode NOTIFY serverChecked)
    Q_PROPERTY(int stunServers READ stunServers NOTIFY serverChecked)
    Q_PROPERTY(int turnServers READ turnServers NOTIFY serverChecked)

public:
    explicit CallMeter(QObject *parent = nullptr);

    bool running() const { return m_timer.isActive(); }
    void setRunning(bool running);
    int seconds() const;
    double appCpu() const { return m_appCpu; }
    double appCpuAverage() const;
    double phoneCpu() const { return m_phoneCpu; }
    double phoneCpuAverage() const;
    int memoryMb() const { return int(m_memoryKb / 1024); }
    int memoryPeakMb() const { return int(m_memoryPeakKb / 1024); }
    QString interfaceName() const { return m_interface; }
    double receiveKbps() const { return m_receiveKbps; }
    double sendKbps() const { return m_sendKbps; }
    double receivedMb() const { return m_received / 1e6; }
    double sentMb() const { return m_sent / 1e6; }
    int batteryStart() const { return m_batteryStart; }
    int batteryNow() const { return m_batteryNow; }
    int cores() const { return m_cores; }
    QString signalingMode() const { return m_signalingMode; }
    int stunServers() const { return m_stun; }
    int turnServers() const { return m_turn; }

    Q_INVOKABLE void reset();
    Q_INVOKABLE void checkServer(const QString &token);
    // All of it as text, with what the user notes (network, HPB, how it went)
    Q_INVOKABLE QString report(const QString &notes) const;

signals:
    void runningChanged();
    void measured();
    void serverChecked();

private:
    void sample();
    static QString readFile(const QString &path);
    static int readBattery();

    QTimer m_timer;
    QElapsedTimer m_clock;
    qint64 m_runMs = 0;           // measured time before the last pause
    QDateTime m_started;
    int m_cores = 1;
    long m_ticksPerSecond = 100;
    qint64 m_lastProcess = -1;
    QPair<qint64, qint64> m_lastSystem { -1, -1 };
    qint64 m_lastSampleMs = 0;
    double m_appCpu = 0;
    double m_phoneCpu = 0;
    double m_appCpuSum = 0;
    double m_phoneCpuSum = 0;
    int m_samples = 0;
    qint64 m_memoryKb = 0;
    qint64 m_memoryPeakKb = 0;
    QHash<QString, QPair<qint64, qint64>> m_lastNet;
    QString m_interface;
    double m_receiveKbps = 0;
    double m_sendKbps = 0;
    qint64 m_received = 0;
    qint64 m_sent = 0;
    int m_batteryStart = -1;
    int m_batteryNow = -1;
    QString m_signalingMode = QStringLiteral("unknown");
    int m_stun = 0;
    int m_turn = 0;
};

#endif
