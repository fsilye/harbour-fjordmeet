// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_SIGNALINGFORMAT_H
#define FJORDMEET_SIGNALINGFORMAT_H

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QUrl>

// The messages of Talk's signaling server (HPB, nextcloud-spreed-signaling)
// that FjordMeet uses (0.11), after the server's protocol documentation;
// kept apart for the tests.
namespace SignalingFormat {

// "https://hpb.example.org/standalone-signaling/" -> wss://…/standalone-signaling/spreed
QUrl websocketUrl(const QString &server);

// hello version 1.0 with the Nextcloud backend's ticket
QJsonObject hello(const QString &backendUrl, const QString &userId, const QString &ticket);
// Into the conversation (roomSession: from POST participants/active), or
// out of it with an empty token
QJsonObject room(const QString &token, const QString &roomSession);
// startedTyping / stoppedTyping to one session of the signaling server
QJsonObject typing(bool started, const QString &sessionId);
QJsonObject bye();

// What came: kind is the message's type ("hello", "room", "event",
// "message", "error", …)
struct Incoming {
    QString kind;
    QString sessionId;        // hello: ours
    QString errorCode;        // error
    QString errorMessage;
    // event room join: {sessionId, name, userId} for each who came
    struct Person { QString sessionId; QString userId; QString name; };
    QList<Person> joined;
    QStringList left;         // event room leave: session ids
    // message: typing from a session
    QString typingFrom;
    bool typingStarted = false;
    bool isTyping = false;
};
Incoming read(const QJsonObject &message);

}

#endif
