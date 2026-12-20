// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for the emoji picker's list made from the downloads
// (TwemojiManager::buildPicker in src/twemoji.cpp). Run with tools/run-tests.sh.

#include <cstdio>
#include <QStringList>
#include "twemoji.h"

static int fails = 0;
static void check(bool ok, const QString &got, int line) {
    if (!ok) { printf("FAIL line %d: got %s\n", line, qPrintable(got)); ++fails; } else printf("ok   line %d\n", line);
}
#define SAME(a, b) do { const QString _g = (a); check(_g == QString::fromUtf8(b), _g, __LINE__); } while (0)

int main() {
    const QByteArray test =
        "# emoji-test.txt\n"
        "# group: Smileys & Emotion\n"
        "# subgroup: face-smiling\n"
        "1F600                                                  ; fully-qualified     # \xF0\x9F\x98\x80 E1.0 grinning face\n"
        "263A FE0F                                              ; fully-qualified     # \xE2\x98\xBA\xEF\xB8\x8F E0.6 smiling face\n"
        "263A                                                   ; unqualified         # \xE2\x98\xBA E0.6 smiling face\n"
        "\n"
        "# group: People & Body\n"
        "1F44B                                                  ; fully-qualified     # \xF0\x9F\x91\x8B E0.6 waving hand\n"
        "1F44B 1F3FB                                            ; fully-qualified     # \xF0\x9F\x91\x8B\xF0\x9F\x8F\xBB E1.0 waving hand: light skin tone\n"
        "# group: Component\n"
        "1F3FB                                                  ; component           # \xF0\x9F\x8F\xBB E1.0 light skin tone\n"
        "# group: Animals & Nature\n"
        "1F431                                                  ; fully-qualified     # \xF0\x9F\x90\xB1 E0.6 cat face\n"
        "# group: Flags\n"
        "1F1F3 1F1F4                                            ; fully-qualified     # \xF0\x9F\x87\xB3\xF0\x9F\x87\xB4 E2.0 flag: Norway\n";
    const QByteArray no =
        "{\"annotations\":{\"annotations\":{"
        "\"\xF0\x9F\x98\x80\":{\"default\":[\"glad\",\"Glisefjes\"],\"tts\":[\"glisefjes\"]},"
        "\"\xE2\x98\xBA\":{\"default\":[\"smil\"]},"
        "\"\xF0\x9F\x90\xB1\":{\"default\":[\"katt\",\"dyr | fjes\"]}}}}";
    const QByteArray en =
        "{\"annotations\":{\"annotations\":{"
        "\"\xF0\x9F\x98\x80\":{\"default\":[\"face\",\"grin\",\"glad\"]}}}}";
    int count = -1;
    const QStringList lines = QString::fromUtf8(TwemojiManager::buildPicker(test, no, en, &count)).split(QLatin1Char('\n'));
    SAME(QString::number(count), "5");
    SAME(QString::number(lines.size()), "5");
    // English name first, then Norwegian, then English words, each once, lower case
    SAME(lines.value(0), "\xF0\x9F\x98\x80\t0\tgrinning face|glad|glisefjes|face|grin");
    // Annotations are found also without U+FE0F
    SAME(lines.value(1), "\xE2\x98\xBA\xEF\xB8\x8F\t0\tsmiling face|smil");
    // No skin tone variants, no components; the groups count past Component
    SAME(lines.value(2), "\xF0\x9F\x91\x8B\t1\twaving hand");
    SAME(lines.value(3), "\xF0\x9F\x90\xB1\t2\tcat face|katt|dyr fjes");
    SAME(lines.value(4), "\xF0\x9F\x87\xB3\xF0\x9F\x87\xB4\t3\tflag norway");
    // Broken downloads give an empty list
    TwemojiManager::buildPicker(QByteArray(), QByteArray("x"), QByteArray(), &count);
    SAME(QString::number(count), "0");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
