// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "appservice.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>

namespace {
const QString Service = QStringLiteral("io.github.fsilye.harbour-fjordmeet");
const QString Path = QStringLiteral("/");
const QString Interface = QStringLiteral("io.github.fsilye.fjordmeet");
}

AppService::AppService(QObject *parent)
    : QDBusVirtualObject(parent)
{
}

bool AppService::registerOnBus()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.registerService(Service))
        return false;
    return bus.registerVirtualObject(Path, this);
}

bool AppService::showOther()
{
    QDBusMessage call = QDBusMessage::createMethodCall(Service, Path, Interface, QStringLiteral("show"));
    const QDBusMessage answer = QDBusConnection::sessionBus().call(call, QDBus::Block, 5000);
    return answer.type() == QDBusMessage::ReplyMessage;
}

QString AppService::introspect(const QString &) const
{
    return QStringLiteral(
        "<interface name=\"io.github.fsilye.fjordmeet\">"
        "<method name=\"show\"/>"
        "<method name=\"openConversation\"><arg name=\"token\" type=\"s\" direction=\"in\"/>"
        "<arg name=\"mode\" type=\"s\" direction=\"in\"/></method>"
        "</interface>");
}

bool AppService::handleMessage(const QDBusMessage &message, const QDBusConnection &connection)
{
    if (message.type() != QDBusMessage::MethodCallMessage || message.interface() != Interface)
        return false;
    QStringList args;
    for (const QVariant &arg : message.arguments())
        args << arg.toString();
    if (message.member() == QStringLiteral("show")) {
        emit showRequested();
    } else if (message.member() == QStringLiteral("openConversation") && !args.isEmpty()) {
        emit conversationRequested(args.value(0), args.value(1, QStringLiteral("open")), args.value(2));
    } else {
        return false;
    }
    if (!message.isReplyRequired())
        return true;
    connection.send(message.createReply());
    return true;
}
