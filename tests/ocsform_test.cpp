// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for form bodies and paths (src/ocsform.cpp). Run with tools/run-tests.sh.

#include <cstdio>
#include "ocs.h"
static int fails = 0;
static void check(bool ok, const QString &got, int line) {
    if (!ok) { printf("FAIL line %d: got %s\n", line, qPrintable(got)); ++fails; } else printf("ok   line %d\n", line);
}
#define SAME(a, b) do { const QString _g = QString::fromLatin1(a); check(_g == QString::fromUtf8(b), _g, __LINE__); } while (0)
int main() {
    // Keys in order (QVariantMap sorts them); + & = and spaces escaped
    SAME(Ocs::form({ { QStringLiteral("roomName"), QStringLiteral("A + B & C = D") },
                     { QStringLiteral("roomType"), 2 } }),
         "roomName=A%20%2B%20B%20%26%20C%20%3D%20D&roomType=2");
    SAME(Ocs::form({ { QStringLiteral("name"), QStringLiteral("Blåbær") } }), "name=Bl%C3%A5b%C3%A6r");
    SAME(Ocs::form({ { QStringLiteral("on"), true }, { QStringLiteral("off"), false } }), "off=0&on=1");
    // Lists as key[]=
    SAME(Ocs::form({ { QStringLiteral("shareTypes"), QStringList{ QStringLiteral("0"), QStringLiteral("1") } } }),
         "shareTypes%5B%5D=0&shareTypes%5B%5D=1");
    SAME(Ocs::form(QVariantMap()), "");
    SAME(Ocs::form({ { QStringLiteral("description"), QString() } }), "description=");
    check(Ocs::spreed(QStringLiteral("v4/room")) == QStringLiteral("/ocs/v2.php/apps/spreed/api/v4/room"),
          Ocs::spreed(QStringLiteral("v4/room")), __LINE__);
    check(Ocs::part(QStringLiteral("a/b c")) == QStringLiteral("a%2Fb%20c"), Ocs::part(QStringLiteral("a/b c")), __LINE__);
    printf("%s: %d failed\n", fails ? "FAILED" : "PASSED", fails);
    return fails ? 1 : 0;
}
