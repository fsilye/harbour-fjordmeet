// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "signalingformat.h"

#include <QJsonArray>
#include <QVariant>

namespace SignalingFormat {

static QString str(const QJsonObject &o, const char *key)
{
    return o.value(QLatin1String(key)).toVariant().toString();
}

QUrl websocketUrl(const QString &server)
{
    QString text = server.trimmed();
    if (text.isEmpty())
        return QUrl();
    if (text.startsWith(QStringLiteral("https://")))
        text = QStringLiteral("wss://") + text.mid(8);
    else if (text.startsWith(QStringLiteral("http://")))
        text = QStringLiteral("ws://") + text.mid(7);
    while (text.endsWith(QLatin1Char('/')))
        text.chop(1);
    if (!text.endsWith(QStringLiteral("/spreed")))
        text += QStringLiteral("/spreed");
    QUrl url(text);
    return url.isValid() && (url.scheme() == QStringLiteral("wss") || url.scheme() == QStringLiteral("ws"))
            ? url : QUrl();
}

QJsonObject hello(const QString &backendUrl, const QString &userId, const QString &ticket)
{
    return QJsonObject{
        { QStringLiteral("type"), QStringLiteral("hello") },
        { QStringLiteral("hello"), QJsonObject{
              { QStringLiteral("version"), QStringLiteral("1.0") },
              { QStringLiteral("auth"), QJsonObject{
                    { QStringLiteral("url"), backendUrl },
                    { QStringLiteral("params"), QJsonObject{
                          { QStringLiteral("userid"), userId },
                          { QStringLiteral("ticket"), ticket } } } } } } }
    };
}

QJsonObject room(const QString &token, const QString &roomSession)
{
    QJsonObject inner{ { QStringLiteral("roomid"), token } };
    if (!token.isEmpty())
        inner.insert(QStringLiteral("sessionid"), roomSession);
    return QJsonObject{ { QStringLiteral("type"), QStringLiteral("room") }, { QStringLiteral("room"), inner } };
}

QJsonObject typing(bool started, const QString &sessionId)
{
    return QJsonObject{
        { QStringLiteral("type"), QStringLiteral("message") },
        { QStringLiteral("message"), QJsonObject{
              { QStringLiteral("recipient"), QJsonObject{
                    { QStringLiteral("type"), QStringLiteral("session") },
                    { QStringLiteral("sessionid"), sessionId } } },
              { QStringLiteral("data"), QJsonObject{
                    { QStringLiteral("type"), started ? QStringLiteral("startedTyping") : QStringLiteral("stoppedTyping") },
                    { QStringLiteral("to"), sessionId } } } } }
    };
}

QJsonObject bye()
{
    return QJsonObject{ { QStringLiteral("type"), QStringLiteral("bye") }, { QStringLiteral("bye"), QJsonObject() } };
}

Incoming read(const QJsonObject &message)
{
    Incoming in;
    in.kind = str(message, "type");
    if (in.kind == QStringLiteral("hello")) {
        in.sessionId = str(message.value(QStringLiteral("hello")).toObject(), "sessionid");
    } else if (in.kind == QStringLiteral("error")) {
        const QJsonObject error = message.value(QStringLiteral("error")).toObject();
        in.errorCode = str(error, "code");
        in.errorMessage = str(error, "message");
    } else if (in.kind == QStringLiteral("event")) {
        const QJsonObject event = message.value(QStringLiteral("event")).toObject();
        if (str(event, "target") == QStringLiteral("room")) {
            for (const QJsonValue &value : event.value(QStringLiteral("join")).toArray()) {
                const QJsonObject j = value.toObject();
                Incoming::Person person;
                person.sessionId = str(j, "sessionid");
                person.userId = str(j, "userid");
                person.name = str(j.value(QStringLiteral("user")).toObject(), "displayname");
                if (person.name.isEmpty())
                    person.name = person.userId;
                if (!person.sessionId.isEmpty())
                    in.joined << person;
            }
            for (const QJsonValue &value : event.value(QStringLiteral("leave")).toArray())
                in.left << value.toString();
        }
    } else if (in.kind == QStringLiteral("message")) {
        const QJsonObject inner = message.value(QStringLiteral("message")).toObject();
        const QJsonObject data = inner.value(QStringLiteral("data")).toObject();
        const QString type = str(data, "type");
        if (type == QStringLiteral("startedTyping") || type == QStringLiteral("stoppedTyping")) {
            in.isTyping = true;
            in.typingStarted = type == QStringLiteral("startedTyping");
            in.typingFrom = str(inner.value(QStringLiteral("sender")).toObject(), "sessionid");
        }
    }
    return in;
}

}
