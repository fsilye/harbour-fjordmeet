// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meterformat.h"

#include <QStringList>

namespace MeterFormat {

qint64 processTicks(const QString &stat)
{
    const int close = stat.lastIndexOf(QLatin1Char(')'));
    if (close < 0)
        return -1;
    // After ")": state ppid pgrp session tty tpgid flags minflt cminflt majflt cmajflt utime stime
    const QStringList fields = stat.mid(close + 1).split(QLatin1Char(' '), QString::SkipEmptyParts);
    if (fields.size() < 13)
        return -1;
    bool ok1 = false, ok2 = false;
    const qint64 user = fields.at(11).toLongLong(&ok1);
    const qint64 system = fields.at(12).toLongLong(&ok2);
    return ok1 && ok2 ? user + system : -1;
}

QPair<qint64, qint64> systemTicks(const QString &stat)
{
    const QString first = stat.section(QLatin1Char('\n'), 0, 0);
    const QStringList fields = first.split(QLatin1Char(' '), QString::SkipEmptyParts);
    if (fields.size() < 5 || fields.first() != QStringLiteral("cpu"))
        return qMakePair(qint64(-1), qint64(-1));
    qint64 all = 0;
    qint64 idle = 0;
    for (int i = 1; i < fields.size() && i <= 8; ++i) {
        const qint64 value = fields.at(i).toLongLong();
        all += value;
        if (i == 4 || i == 5)   // idle, iowait
            idle += value;
    }
    return qMakePair(all - idle, all);
}

qint64 residentKb(const QString &status)
{
    for (const QString &line : status.split(QLatin1Char('\n'))) {
        if (line.startsWith(QStringLiteral("VmRSS:"))) {
            const QStringList fields = line.split(QLatin1Char(' '), QString::SkipEmptyParts);
            if (fields.size() >= 2)
                return fields.at(1).toLongLong();
        }
    }
    return -1;
}

QHash<QString, QPair<qint64, qint64>> netBytes(const QString &dev)
{
    QHash<QString, QPair<qint64, qint64>> result;
    for (const QString &line : dev.split(QLatin1Char('\n'))) {
        const int colon = line.indexOf(QLatin1Char(':'));
        if (colon < 0)
            continue;
        const QString name = line.left(colon).trimmed();
        if (name.isEmpty() || name == QStringLiteral("lo"))
            continue;
        const QStringList fields = line.mid(colon + 1).split(QLatin1Char(' '), QString::SkipEmptyParts);
        if (fields.size() < 9)
            continue;
        result.insert(name, qMakePair(fields.at(0).toLongLong(), fields.at(8).toLongLong()));
    }
    return result;
}

}
