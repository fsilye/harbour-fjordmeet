// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_STATUSFORMAT_H
#define FJORDMEET_STATUSFORMAT_H

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QString>

// Reading and writing the user's status and account data (0.12.4), apart
// from the network so it can be tested.
namespace StatusFormat {

// When a status message is cleared, for the choices of the status page:
// "never" (an invalid time), "30m", "1h", "4h", "day" (the end of today),
// "week" (the end of this week, Sunday). Local time.
QDateTime clearAt(const QString &kind, const QDateTime &now);

// The choice that fits a predefined status's clearAt
// ({"type":"period","time":3600} -> "1h", {"type":"end-of","time":"day"}
// -> "day"); "never" when it has none or one not offered
QString kindOf(const QJsonValue &clearAt);

// The size in an answer to PROPFIND with <oc:size/>, -1 if none
qint64 davSize(const QByteArray &xml);

// cloud/user's quota: used and total bytes; total -1 when unlimited
void quota(const QJsonObject &quota, qint64 *used, qint64 *total);

}

#endif
