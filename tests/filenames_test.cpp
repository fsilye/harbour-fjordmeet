// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for file names (src/filenames.cpp). Run with tools/run-tests.sh.

#include <cstdio>
#include "filenames.h"
static int fails = 0;
static void check(bool ok, const QString &got, int line) {
    if (!ok) { printf("FAIL line %d: got %s\n", line, qPrintable(got)); ++fails; } else printf("ok   line %d\n", line);
}
#define SAME(a, b) do { const QString _g = (a); check(_g == QString::fromUtf8(b), _g, __LINE__); } while (0)
int main() {
    using FileNames::safe;
    using FileNames::numbered;
    SAME(safe(QStringLiteral("bilde.jpg")), "bilde.jpg");
    SAME(safe(QStringLiteral("../../etc/passwd")), "_.._etc_passwd");
    SAME(safe(QStringLiteral("a/b\\c:d*e?f\"g<h>i|j")), "a_b_c_d_e_f_g_h_i_j");
    SAME(safe(QStringLiteral(".skjult")), "skjult");
    SAME(safe(QStringLiteral("  to   mellomrom \n")), "to mellomrom");
    SAME(safe(QStringLiteral("...")), "file");
    SAME(safe(QString()), "file");
    SAME(safe(QStringLiteral("Æøå blåbær.png")), "Æøå blåbær.png");
    check(safe(QString(300, QLatin1Char('x'))).length() == 200, QString(), __LINE__);
    SAME(numbered(QStringLiteral("bilde.jpg"), 1), "bilde.jpg");
    SAME(numbered(QStringLiteral("bilde.jpg"), 2), "bilde (2).jpg");
    SAME(numbered(QStringLiteral("arkiv.tar.gz"), 3), "arkiv.tar (3).gz");
    SAME(numbered(QStringLiteral("README"), 2), "README (2)");
    SAME(numbered(QStringLiteral(".bashrc"), 2), ".bashrc (2)");
    printf("%s: %d failed\n", fails ? "FAILED" : "PASSED", fails);
    return fails ? 1 : 0;
}
