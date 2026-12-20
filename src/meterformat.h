// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_METERFORMAT_H
#define FJORDMEET_METERFORMAT_H

#include <QHash>
#include <QPair>
#include <QString>

// Reading /proc for the call measurements (0.11, stop point 4); kept apart
// for the tests.
namespace MeterFormat {

// /proc/self/stat: utime + stime in clock ticks; -1 if unreadable. The
// command in parentheses may hold spaces.
qint64 processTicks(const QString &stat);

// /proc/stat's first line: {busy ticks, all ticks}; {-1, -1} if unreadable
QPair<qint64, qint64> systemTicks(const QString &stat);

// /proc/self/status: VmRSS in kB; -1 if missing
qint64 residentKb(const QString &status);

// /proc/net/dev: {interface: {received bytes, sent bytes}}, without lo
QHash<QString, QPair<qint64, qint64>> netBytes(const QString &dev);

}

#endif
