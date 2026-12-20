// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for the signaling server's messages (src/signalingformat.cpp) and
// reading /proc (src/meterformat.cpp). Run with tools/run-tests.sh.

#include <cstdio>
#include <QJsonDocument>
#include "signalingformat.h"
#include "meterformat.h"

static int fails = 0;
static void check(bool ok, const QString &got, int line) {
    if (!ok) { printf("FAIL line %d: got %s\n", line, qPrintable(got)); ++fails; } else printf("ok   line %d\n", line);
}
#define SAME(a, b) do { const QString _g = (a); check(_g == QString::fromUtf8(b), _g, __LINE__); } while (0)
#define TRUE(a) check((a), QStringLiteral(#a), __LINE__)
static QString text(const QJsonObject &o) { return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)); }
static QJsonObject json(const char *t) { return QJsonDocument::fromJson(QByteArray(t)).object(); }

int main() {
    using namespace SignalingFormat;
    // Addresses
    SAME(websocketUrl(QStringLiteral("https://hpb.example.org/standalone-signaling/")).toString(),
         "wss://hpb.example.org/standalone-signaling/spreed");
    SAME(websocketUrl(QStringLiteral("http://10.0.0.2:8080")).toString(), "ws://10.0.0.2:8080/spreed");
    SAME(websocketUrl(QStringLiteral("wss://hpb.example.org/spreed")).toString(), "wss://hpb.example.org/spreed");
    TRUE(!websocketUrl(QString()).isValid());
    TRUE(!websocketUrl(QStringLiteral("ftp://x")).isValid());

    // What is sent
    SAME(text(hello(QStringLiteral("https://c.example/ocs/v2.php/apps/spreed/api/v3/signaling/backend"),
                    QStringLiteral("kari"), QStringLiteral("t1"))),
         R"({"hello":{"auth":{"params":{"ticket":"t1","userid":"kari"},"url":"https://c.example/ocs/v2.php/apps/spreed/api/v3/signaling/backend"},"version":"1.0"},"type":"hello"})");
    SAME(text(room(QStringLiteral("abc"), QStringLiteral("nc1"))), R"({"room":{"roomid":"abc","sessionid":"nc1"},"type":"room"})");
    SAME(text(room(QString(), QString())), R"({"room":{"roomid":""},"type":"room"})");
    SAME(text(typing(true, QStringLiteral("s2"))),
         R"({"message":{"data":{"to":"s2","type":"startedTyping"},"recipient":{"sessionid":"s2","type":"session"}},"type":"message"})");
    SAME(text(typing(false, QStringLiteral("s2"))),
         R"({"message":{"data":{"to":"s2","type":"stoppedTyping"},"recipient":{"sessionid":"s2","type":"session"}},"type":"message"})");

    // What comes
    Incoming in = read(json(R"({"type":"hello","hello":{"sessionid":"me1","resumeid":"r","userid":"frank"}})"));
    SAME(in.kind, "hello"); SAME(in.sessionId, "me1");
    in = read(json(R"({"type":"event","event":{"target":"room","type":"join","join":[
        {"sessionid":"s2","userid":"kari","user":{"displayname":"Kari Nordmann"}},
        {"sessionid":"s3","userid":"","user":{}}, {"userid":"nosession"}]}})"));
    TRUE(in.joined.size() == 2);
    SAME(in.joined.at(0).name, "Kari Nordmann"); SAME(in.joined.at(0).userId, "kari");
    SAME(in.joined.at(1).sessionId, "s3");
    in = read(json(R"({"type":"event","event":{"target":"room","type":"leave","leave":["s2"]}})"));
    TRUE(in.left == QStringList{ QStringLiteral("s2") });
    in = read(json(R"({"type":"message","message":{"sender":{"type":"session","sessionid":"s2","userid":"kari"},
        "data":{"type":"startedTyping","to":"me1"}}})"));
    TRUE(in.isTyping); TRUE(in.typingStarted); SAME(in.typingFrom, "s2");
    in = read(json(R"({"type":"message","message":{"sender":{"sessionid":"s2"},"data":{"type":"stoppedTyping"}}})"));
    TRUE(in.isTyping); TRUE(!in.typingStarted);
    in = read(json(R"({"type":"message","message":{"sender":{"sessionid":"s2"},"data":{"type":"offer"}}})"));
    TRUE(!in.isTyping);
    in = read(json(R"({"type":"error","error":{"code":"invalid_token","message":"The ticket is wrong"}})"));
    SAME(in.errorCode, "invalid_token");

    // /proc
    using namespace MeterFormat;
    TRUE(processTicks(QStringLiteral("1234 (harbour fjord) S 1 1234 1234 0 -1 4194560 500 0 0 0 250 50 0 0 20 0 9 0 100"))
         == 300);
    TRUE(processTicks(QStringLiteral("garbage")) == -1);
    const auto sys = systemTicks(QStringLiteral("cpu  100 0 50 800 50 0 0 0 0 0\ncpu0 1 2 3 4\n"));
    TRUE(sys.first == 150 && sys.second == 1000);
    TRUE(systemTicks(QString()).second == -1);
    TRUE(residentKb(QStringLiteral("Name:\tx\nVmPeak:\t 900 kB\nVmRSS:\t  204800 kB\n")) == 204800);
    TRUE(residentKb(QStringLiteral("Name:\tx\n")) == -1);
    const auto net = netBytes(QStringLiteral(
        "Inter-|   Receive                                                |  Transmit\n"
        " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n"
        "    lo: 5000      10    0    0    0     0          0         0     5000      10    0    0    0     0       0          0\n"
        " wlan0: 123456   100    0    0    0     0          0         0    65432      90    0    0    0     0       0          0\n"
        "rmnet_data0:7    1    0    0    0     0          0         0        8       1    0    0    0     0       0          0\n"));
    TRUE(!net.contains(QStringLiteral("lo")));
    TRUE(net.value(QStringLiteral("wlan0")).first == 123456 && net.value(QStringLiteral("wlan0")).second == 65432);
    TRUE(net.value(QStringLiteral("rmnet_data0")).first == 7 && net.value(QStringLiteral("rmnet_data0")).second == 8);

    printf("%s: %d failed\n", fails ? "FAILED" : "PASSED", fails);
    return fails ? 1 : 0;
}
