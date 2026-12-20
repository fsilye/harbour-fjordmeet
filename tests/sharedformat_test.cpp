// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for shared items and search results (src/sharedformat.cpp). Run
// with tools/run-tests.sh.

#include <cstdio>
#include <QJsonDocument>
#include "sharedformat.h"

static int fails = 0;
static void check(bool ok, const QString &got, int line) {
    if (!ok) { printf("FAIL line %d: got %s\n", line, qPrintable(got)); ++fails; } else printf("ok   line %d\n", line);
}
#define SAME(a, b) do { const QString _g = (a); check(_g == QString::fromUtf8(b), _g, __LINE__); } while (0)
#define TRUE(a) check((a), QStringLiteral(#a), __LINE__)

static QJsonObject json(const char *text) { return QJsonDocument::fromJson(QByteArray(text)).object(); }

int main() {
    // A picture: the file, with id and size as strings, as Talk sends them
    QVariantMap file = SharedFormat::item(json(R"({"id": 812, "actorDisplayName": "Kari",
        "timestamp": 1766230000, "message": "{file}",
        "messageParameters": {"actor": {"type": "user", "id": "kari", "name": "Kari"},
            "file": {"type": "file", "id": "4411", "name": "Fjord.jpg", "path": "Talk/Fjord.jpg",
                     "mimetype": "image/jpeg", "size": "20480", "preview-available": "yes"}}})"));
    SAME(file.value(QStringLiteral("kind")).toString(), "file");
    SAME(file.value(QStringLiteral("name")).toString(), "Fjord.jpg");
    SAME(file.value(QStringLiteral("text")).toString(), "Fjord.jpg");
    TRUE(file.value(QStringLiteral("messageId")).toLongLong() == 812);
    TRUE(file.value(QStringLiteral("timestamp")).toLongLong() == 1766230000);
    const QVariantMap f = file.value(QStringLiteral("file")).toMap();
    SAME(f.value(QStringLiteral("id")).toString(), "4411");
    SAME(f.value(QStringLiteral("path")).toString(), "Talk/Fjord.jpg");
    TRUE(f.value(QStringLiteral("size")).toLongLong() == 20480);
    TRUE(f.value(QStringLiteral("preview")).toBool());

    // A poll
    QVariantMap poll = SharedFormat::item(json(R"({"id": 900, "message": "{object}",
        "messageParameters": {"object": {"type": "talk-poll", "id": "17", "name": "Pizza eller taco?"}}})"));
    SAME(poll.value(QStringLiteral("kind")).toString(), "poll");
    TRUE(poll.value(QStringLiteral("pollId")).toInt() == 17);
    SAME(poll.value(QStringLiteral("name")).toString(), "Pizza eller taco?");

    // A place, and something without parameters
    SAME(SharedFormat::item(json(R"({"message": "{object}", "messageParameters": {"object":
        {"type": "geo-location", "id": "geo:60.39,5.32", "name": "Bryggen"}}})")).value(QStringLiteral("kind")).toString(),
         "location");
    SAME(SharedFormat::item(json(R"({"message": "hei", "messageParameters": []})")).value(QStringLiteral("kind")).toString(),
         "other");

    // A search result
    QVariantMap entry = SharedFormat::searchEntry(json(R"({"title": "Ola", "subline": "Møtet er flyttet",
        "attributes": {"conversation": "abc123", "messageId": "4242", "timestamp": "1766230100"}})"));
    TRUE(entry.value(QStringLiteral("messageId")).toLongLong() == 4242);
    SAME(entry.value(QStringLiteral("token")).toString(), "abc123");
    SAME(entry.value(QStringLiteral("actorName")).toString(), "Ola");
    SAME(entry.value(QStringLiteral("text")).toString(), "Møtet er flyttet");
    TRUE(entry.value(QStringLiteral("timestamp")).toLongLong() == 1766230100);
    TRUE(SharedFormat::searchEntry(json(R"({"title": "x"})")).value(QStringLiteral("messageId")).toLongLong() == 0);

    // Matching: every word, any case; å is not a
    TRUE(SharedFormat::matches(QStringLiteral("Møtet er FLYTTET til fredag"), QStringLiteral("flyttet møtet")));
    TRUE(SharedFormat::matches(QStringLiteral("ÆRLIG TALT"), QStringLiteral("ærlig")));
    TRUE(!SharedFormat::matches(QStringLiteral("Møtet er flyttet"), QStringLiteral("flyttet torsdag")));
    TRUE(!SharedFormat::matches(QStringLiteral("Året"), QStringLiteral("aret")));
    TRUE(!SharedFormat::matches(QStringLiteral("noe"), QStringLiteral("   ")));

    printf("%s: %d failed\n", fails ? "FAILED" : "PASSED", fails);
    return fails ? 1 : 0;
}
