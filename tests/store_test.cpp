// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for the local database (src/store.cpp). Run with tools/run-tests.sh.

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <cstdio>
#include "store.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } else printf("ok   %s\n", #c); } while (0)
static QJsonArray arr(const char *j) { return QJsonDocument::fromJson(QByteArray(j)).array(); }
static QJsonObject obj(const char *j) { return QJsonDocument::fromJson(QByteArray(j)).object(); }
static QString S(const char *t) { return QString::fromUtf8(t); }
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    app.setOrganizationName(S("t")); app.setApplicationName(S("t"));

    // Placeholders in messages
    CHECK(Store::plainText(obj(R"({"message":"Ser dere klokka 10? {mention-user1} tar du med skissene?",
        "messageParameters":{"mention-user1":{"type":"user","id":"frank","name":"Frank"}}})"))
          == S("Ser dere klokka 10? @Frank tar du med skissene?"));
    CHECK(Store::plainText(obj(R"({"message":"{actor} added {user}","systemMessage":"user_added",
        "messageParameters":{"actor":{"type":"user","id":"kari","name":"Kari"},"user":{"type":"user","id":"ola","name":"Ola"}}})"))
          == S("Kari added Ola"));
    CHECK(Store::plainText(obj(R"({"message":"{file}","messageParameters":{"file":{"type":"file","name":"forside.png"}}})"))
          == S("forside.png"));
    CHECK(Store::plainText(obj(R"({"message":"kode: {ikke} her\nny linje","messageParameters":[]})"))
          == S("kode: {ikke} her ny linje"));

    Store &s = Store::instance();
    s.remove();
    CHECK(s.open(S("https://x"), S("me")));
    s.saveConversations(arr(R"([
      {"token":"aaa","type":2,"name":"prosjekt","displayName":"Prosjekt Fjord","unreadMessages":3,
       "unreadMention":true,"unreadMentionDirect":true,"isFavorite":true,"hasCall":false,"lastActivity":1766220000,
       "readOnly":0,"avatarVersion":"v1",
       "lastMessage":{"actorType":"users","actorId":"kari","actorDisplayName":"Kari","message":"Ser dere klokka 10?",
                      "messageParameters":[],"systemMessage":"","messageType":"comment"}},
      {"token":"bbb","type":1,"name":"ola","displayName":"Ola Berg","unreadMessages":0,"isFavorite":true,
       "lastActivity":1766210000,"status":"away",
       "lastMessage":{"actorType":"users","actorId":"me","actorDisplayName":"Meg","message":"Takk for sist!","messageParameters":[]}},
      {"token":"ccc","type":2,"displayName":"Familien","unreadMessages":12,"lastActivity":1766100000,"hasCall":true,
       "lastMessage":{"actorType":"users","actorId":"mor","actorDisplayName":"Mamma","message":"","messageType":"comment_deleted","messageParameters":[]}},
      {"token":"ddd","type":3,"displayName":"Styret","lastActivity":1766200000,
       "lastMessage":{"actorType":"users","actorId":"me","actorDisplayName":"Meg","message":"{actor} started a call","systemMessage":"call_started",
                      "messageParameters":{"actor":{"type":"user","id":"me","name":"Meg"}}}},
      {"token":"eee","type":2,"displayName":"Gammelt","isArchived":true,"lastActivity":1766300000,"lastMessage":[]},
      {"token":"fff","type":4,"displayName":"Talk updates","lastActivity":"1766000000","readOnly":1,"lastMessage":{}}
    ])"), S("me"));
    QVector<Store::Conversation> c = s.conversations();
    CHECK(c.size() == 6);
    // Favourites first, newest first
    CHECK(c[0].token == S("aaa") && c[1].token == S("bbb") && c[2].token == S("eee") && c[3].token == S("ddd") && c[4].token == S("ccc") && c[5].token == S("fff"));
    CHECK(c[0].unread == 3 && c[0].unreadMention && c[0].unreadMentionDirect && c[0].favorite && c[0].avatarVersion == S("v1"));
    CHECK(c[0].lastActor == S("Kari") && !c[0].lastActorIsMe && c[0].lastText == S("Ser dere klokka 10?"));
    CHECK(c[1].lastActorIsMe && c[1].status == S("away") && c[1].name == S("ola"));
    CHECK(c[4].hasCall && c[4].lastDeleted && c[4].lastText.isEmpty() && c[4].unread == 12);
    // System message: no "You:" and no actor prefix
    CHECK(c[3].lastActor.isEmpty() && !c[3].lastActorIsMe && c[3].lastText == S("Meg started a call"));
    CHECK(c[2].archived && c[2].lastText.isEmpty());
    CHECK(c[5].readOnly && c[5].lastActivity == 1766000000);

    // A conversation left on the server disappears
    s.saveConversations(arr(R"([{"token":"bbb","type":1,"displayName":"Ola Berg","lastActivity":1}])"), S("me"));
    CHECK(s.conversations().size() == 1);

    // Another account: starts afresh
    s.setMeta(S("lastSync"), S("x"));
    CHECK(s.open(S("https://other"), S("me")));
    CHECK(s.conversations().isEmpty() && s.meta(S("lastSync")).isEmpty());
    s.remove();
    CHECK(!s.isOpen());
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails;
}
