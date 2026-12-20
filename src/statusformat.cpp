// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "statusformat.h"

#include <QRegExp>

namespace StatusFormat {

QDateTime clearAt(const QString &kind, const QDateTime &now)
{
    if (kind == QLatin1String("30m"))
        return now.addSecs(30 * 60);
    if (kind == QLatin1String("1h"))
        return now.addSecs(3600);
    if (kind == QLatin1String("4h"))
        return now.addSecs(4 * 3600);
    if (kind == QLatin1String("day") || kind == QLatin1String("week")) {
        QDate day = now.date();
        if (kind == QLatin1String("week"))
            day = day.addDays(7 - day.dayOfWeek());   // Monday 1 ... Sunday 7
        return QDateTime(day, QTime(23, 59, 59), now.timeSpec());
    }
    return QDateTime();
}

QString kindOf(const QJsonValue &value)
{
    const QJsonObject clear = value.toObject();
    const QString type = clear.value(QStringLiteral("type")).toString();
    const QJsonValue time = clear.value(QStringLiteral("time"));
    if (type == QLatin1String("period")) {
        const int seconds = time.isString() ? time.toString().toInt() : time.toInt();
        if (seconds == 30 * 60)
            return QStringLiteral("30m");
        if (seconds == 3600)
            return QStringLiteral("1h");
        if (seconds == 4 * 3600)
            return QStringLiteral("4h");
    } else if (type == QLatin1String("end-of")) {
        const QString t = time.toString();
        if (t == QLatin1String("day") || t == QLatin1String("week"))
            return t;
    }
    return QStringLiteral("never");
}

qint64 davSize(const QByteArray &xml)
{
    QRegExp size(QStringLiteral("<(?:[A-Za-z0-9]+:)?size>\\s*(\\d+)\\s*</"));
    if (size.indexIn(QString::fromUtf8(xml)) < 0)
        return -1;
    return size.cap(1).toLongLong();
}

static qint64 number(const QJsonValue &value)
{
    return value.isString() ? value.toString().toLongLong() : qint64(value.toDouble());
}

void quota(const QJsonObject &quota, qint64 *used, qint64 *total)
{
    *used = qMax<qint64>(0, number(quota.value(QStringLiteral("used"))));
    // "quota" below 0: no limit (-3 unlimited, -2 not computed, -1 uninitialized)
    const qint64 limit = number(quota.value(QStringLiteral("quota")));
    const qint64 all = number(quota.value(QStringLiteral("total")));
    *total = quota.contains(QStringLiteral("quota")) && limit < 0 ? -1 : (all > 0 ? all : -1);
}

}
