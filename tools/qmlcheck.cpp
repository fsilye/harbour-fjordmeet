// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Compiles every QML file with Silica, without a screen, and prints syntax
// errors, unknown types and unknown properties. Run through
// tools/check-qml.sh. Register the app's C++ types here as they come, in
// step with src/main.cpp.

#include <QGuiApplication>
#include <QQmlEngine>
#include <QQmlContext>
#include <QQmlComponent>
#include <QtQml>
#include <QDirIterator>
#include <cstdio>
#include "account.h"
#include "conversationsmodel.h"
#include "chatmodel.h"
#include "framemeter.h"
#include "mentionsmodel.h"
#include "syncengine.h"
#include "voicerecorder.h"
#include "richtexthelper.h"
#include "room.h"
#include "participantsmodel.h"
#include "calendars.h"
#include "peoplemodel.h"
#include "openconversationsmodel.h"
#include "poll.h"
#include "shareditemsmodel.h"
#include "messagesearchmodel.h"
#include "signaling.h"
#include "callmeter.h"
#include "twemoji.h"
#include "qrscanner.h"

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    qmlRegisterUncreatableType<Account>("FjordMeet", 1, 0, "Account", QStringLiteral("x"));
    qmlRegisterUncreatableType<SyncEngine>("FjordMeet", 1, 0, "SyncEngine", QStringLiteral("x"));
    qmlRegisterUncreatableType<ConversationsModel>("FjordMeet", 1, 0, "ConversationsModel", QStringLiteral("x"));
    qmlRegisterType<ChatModel>("FjordMeet", 1, 0, "ChatModel");
    qmlRegisterType<MentionsModel>("FjordMeet", 1, 0, "MentionsModel");
    qmlRegisterType<VoiceRecorder>("FjordMeet", 1, 0, "VoiceRecorder");
    qmlRegisterType<RichTextHelper>("FjordMeet", 1, 0, "RichTextHelper");
    qmlRegisterType<Room>("FjordMeet", 1, 0, "Room");
    qmlRegisterType<ParticipantsModel>("FjordMeet", 1, 0, "ParticipantsModel");
    qmlRegisterType<Calendars>("FjordMeet", 1, 0, "Calendars");
    qmlRegisterType<PeopleModel>("FjordMeet", 1, 0, "PeopleModel");
    qmlRegisterType<OpenConversationsModel>("FjordMeet", 1, 0, "OpenConversationsModel");
    qmlRegisterType<Poll>("FjordMeet", 1, 0, "Poll");
    qmlRegisterType<SharedItemsModel>("FjordMeet", 1, 0, "SharedItemsModel");
    qmlRegisterType<MessageSearchModel>("FjordMeet", 1, 0, "MessageSearchModel");
    qmlRegisterType<Signaling>("FjordMeet", 1, 0, "Signaling");
    qmlRegisterType<QrScanner>("FjordMeet", 1, 0, "QrScanner");
    qmlRegisterType<CallMeter>("FjordMeet", 1, 0, "CallMeter");
    QQmlEngine engine;
    FrameMeter meter;
    engine.rootContext()->setContextProperty(QStringLiteral("frameMeter"), &meter);
    TwemojiManager twemoji;
    engine.addImageProvider(QStringLiteral("twemoji"), new TwemojiProvider(&twemoji));
    engine.rootContext()->setContextProperty(QStringLiteral("twemoji"), &twemoji);
    int bad = 0;
    QDirIterator it(QString::fromLatin1(argv[1]), QStringList() << QStringLiteral("*.qml"), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString f = it.next();
        QQmlComponent c(&engine, QUrl::fromLocalFile(f));
        while (c.isLoading()) app.processEvents();
        if (c.isError()) { ++bad; for (auto &e : c.errors()) printf("%s\n", qPrintable(e.toString())); }
        else printf("ok %s\n", qPrintable(f));
    }
    return bad;
}
