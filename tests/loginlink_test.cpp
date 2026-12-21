// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for src/loginlink.cpp. Run with tools/run-tests.sh.

#include <cstdio>
#include "loginlink.h"

static int fails = 0;
static void check(bool ok, const QString &got, int line) {
    if (!ok) { printf("FAIL line %d: got %s\n", line, qPrintable(got)); ++fails; } else printf("ok   line %d\n", line);
}
static QString parts(const char *link) {
    QString s, u, p;
    if (!LoginLink::parse(QString::fromUtf8(link), &s, &u, &p))
        return QStringLiteral("-");
    return s + QLatin1Char('|') + u + QLatin1Char('|') + p;
}
#define SAME(link, b) do { const QString _g = parts(link); check(_g == QString::fromUtf8(b), _g, __LINE__); } while (0)

int main() {
    SAME("nc://login/user:frank&password:Ab3dE-fGh5J&server:https://sky.example.no",
         "https://sky.example.no|frank|Ab3dE-fGh5J");
    // Other order, a path, spaces around, upper case scheme
    SAME("  NC://login/server:https://example.org/nextcloud&user:anna&password:xyz \n",
         "https://example.org/nextcloud|anna|xyz");
    // A login name with @ and with an & in it
    SAME("nc://login/user:anna@example.org&password:pw&server:https://e.org", "https://e.org|anna@example.org|pw");
    SAME("nc://login/user:tom&jerry&password:pw&server:https://e.org", "https://e.org|tom&jerry|pw");
    // Percent-encoded login name
    SAME("nc://login/user:ola%20nordmann&password:pw&server:https://e.org", "https://e.org|ola nordmann|pw");
    // Not login links
    SAME("https://sky.example.no", "-");
    SAME("nc://login/user:frank&password:pw", "-");
    SAME("nc://login/user:&password:pw&server:https://e.org", "-");
    SAME("nc://login/user:a&password:pw&server:ftp://e.org", "-");
    SAME("nc://login/user:a&user:b&password:pw&server:https://e.org", "-");
    SAME("nc://login/xuser:a&password:pw&server:https://e.org", "-");
    SAME("", "-");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
