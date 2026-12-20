// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for src/statusformat.cpp. Run with tools/run-tests.sh.

#include <cstdio>
#include <QJsonDocument>
#include "statusformat.h"

static int fails = 0;
static void check(bool ok, const QString &got, int line) {
    if (!ok) { printf("FAIL line %d: got %s\n", line, qPrintable(got)); ++fails; } else printf("ok   line %d\n", line);
}
#define SAME(a, b) do { const QString _g = (a); check(_g == QString::fromUtf8(b), _g, __LINE__); } while (0)
static QJsonValue json(const char *t) { return QJsonDocument::fromJson(QByteArray(t)).object().value(QStringLiteral("v")); }
static QString when(const QDateTime &t) { return t.isValid() ? t.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")) : QStringLiteral("never"); }

int main() {
    using namespace StatusFormat;
    // Wednesday 2026-12-16 10:15
    const QDateTime now(QDate(2026, 12, 16), QTime(10, 15, 0));
    SAME(when(clearAt(QStringLiteral("30m"), now)), "2026-12-16 10:45:00");
    SAME(when(clearAt(QStringLiteral("1h"), now)), "2026-12-16 11:15:00");
    SAME(when(clearAt(QStringLiteral("4h"), now)), "2026-12-16 14:15:00");
    SAME(when(clearAt(QStringLiteral("day"), now)), "2026-12-16 23:59:59");
    SAME(when(clearAt(QStringLiteral("week"), now)), "2026-12-20 23:59:59");
    // On a Sunday the week ends the same day
    SAME(when(clearAt(QStringLiteral("week"), QDateTime(QDate(2026, 12, 20), QTime(9, 0)))), "2026-12-20 23:59:59");
    SAME(when(clearAt(QStringLiteral("never"), now)), "never");
    SAME(when(clearAt(QString(), now)), "never");

    SAME(kindOf(json("{\"v\":{\"type\":\"period\",\"time\":3600}}")), "1h");
    SAME(kindOf(json("{\"v\":{\"type\":\"period\",\"time\":1800}}")), "30m");
    SAME(kindOf(json("{\"v\":{\"type\":\"period\",\"time\":\"14400\"}}")), "4h");
    SAME(kindOf(json("{\"v\":{\"type\":\"end-of\",\"time\":\"day\"}}")), "day");
    SAME(kindOf(json("{\"v\":{\"type\":\"end-of\",\"time\":\"week\"}}")), "week");
    SAME(kindOf(json("{\"v\":null}")), "never");
    SAME(kindOf(json("{\"v\":{\"type\":\"period\",\"time\":60}}")), "never");

    SAME(QString::number(davSize("<?xml version=\"1.0\"?><d:multistatus xmlns:d=\"DAV:\" xmlns:oc=\"http://owncloud.org/ns\">"
                                 "<d:response><d:propstat><d:prop><oc:size>356515840</oc:size></d:prop></d:propstat></d:response></d:multistatus>")),
         "356515840");
    SAME(QString::number(davSize("<d:prop><d:getcontentlength>12</d:getcontentlength></d:prop>")), "-1");
    SAME(QString::number(davSize("")), "-1");

    qint64 used = 0, total = 0;
    quota(QJsonDocument::fromJson("{\"free\":7800000000,\"used\":2200000000,\"total\":10000000000,\"relative\":22,\"quota\":10000000000}").object(), &used, &total);
    SAME(QString::number(used) + QLatin1Char(' ') + QString::number(total), "2200000000 10000000000");
    quota(QJsonDocument::fromJson("{\"free\":-3,\"used\":512,\"total\":512,\"relative\":0,\"quota\":-3}").object(), &used, &total);
    SAME(QString::number(used) + QLatin1Char(' ') + QString::number(total), "512 -1");
    quota(QJsonDocument::fromJson("{\"used\":\"100\",\"total\":\"400\",\"quota\":\"400\"}").object(), &used, &total);
    SAME(QString::number(used) + QLatin1Char(' ') + QString::number(total), "100 400");

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
