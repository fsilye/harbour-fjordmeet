// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QGuiApplication>
#include <QDebug>
#include <QQmlContext>
#include <QQmlEngine>
#include <QtQml>
#include <QQuickView>
#include <QScopedPointer>

#include <sailfishapp.h>

#include "account.h"
#include "appservice.h"
#include "authnetwork.h"
#include "chatmodel.h"
#include "files.h"
#include "framemeter.h"
#include "mentionsmodel.h"
#include "notifier.h"
#include "outbox.h"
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
#include "settings.h"
#include "myaccount.h"
#include "qrscanner.h"
#include "twemoji.h"
#include "conversationsmodel.h"
#include "store.h"
#include "syncengine.h"
#include "voicerecorder.h"

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    // The same names as in the .desktop file: Sailjail lets the app write only to their folders
    app->setOrganizationName(QStringLiteral("io.github.fsilye"));
    app->setApplicationName(QStringLiteral("harbour-fjordmeet"));
    app->setApplicationVersion(QStringLiteral(APP_VERSION));
    // Before any QSettings: in the folder Sailjail lets the app keep
    Settings::placeInAppFolder();

    // Account.LoggedIn etc. in QML; the one account is the context property "account"
    qmlRegisterUncreatableType<Account>("FjordMeet", 1, 0, "Account",
                                        QStringLiteral("Use the context property account"));
    qmlRegisterUncreatableType<SyncEngine>("FjordMeet", 1, 0, "SyncEngine",
                                           QStringLiteral("Use the context property sync"));
    qmlRegisterUncreatableType<ConversationsModel>("FjordMeet", 1, 0, "ConversationsModel",
                                                   QStringLiteral("Use the context property conversations"));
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
    qmlRegisterType<CallMeter>("FjordMeet", 1, 0, "CallMeter");
    qmlRegisterType<QrScanner>("FjordMeet", 1, 0, "QrScanner");
    // Started by systemd at boot (rpm/harbour-fjordmeet.service): no window
    // until the user opens the app
    const bool background = app->arguments().contains(QStringLiteral("--background"))
            || qgetenv("FJORDMEET_BACKGROUND") == "1";
    // One instance: a second start shows the first one's window
    AppService service;
    if (!service.registerOnBus()) {
        // Another instance runs. After an update it may still be the old
        // version: then this one takes over (0.11.2).
        const QString other = AppService::otherVersion();
        const bool older = !other.isEmpty() && other != QCoreApplication::applicationVersion();
        if (older) {
            qInfo() << "app: version" << other << "is running; ending it for" << QCoreApplication::applicationVersion();
            AppService::endOther();
        }
        if (!older || !service.registerOnBus()) {
            if (other.isEmpty())
                qInfo() << "app: another instance runs (older than 0.11.2 or not answering)";
            if (background || AppService::showOther())
                return 0;
        }
    }
    Settings settings;
    if (background && !settings.background())
        return 0;
    Account account;
    // The local database and keeping it up to date
    SyncEngine sync(&account);
    ConversationsModel conversations(&sync);
    // Sends what the user writes, also what was written offline
    Outbox outbox(&account, &sync);
    // Downloads, uploads and sharing of files
    Files files(&account);
    // Notifications for new messages, also while the window is closed
    Notifier notifier(&account, &settings);
    // My account: status and status message, space used (0.12.4)
    MyAccount myAccount(&account, &notifier, &settings);
    QObject::connect(&notifier, &Notifier::replyRequested, &outbox, &Outbox::sendText);
    QObject::connect(&service, &AppService::conversationRequested, &notifier, &Notifier::action);
    // Avatars are loaded by QML: with the account's login, only for its server
    AuthNetworkFactory networkFactory;
    // How smoothly the window draws, for the scroll test (stop point 1)
    FrameMeter frameMeter;

    // Without a window it keeps running when notifications want it
    app->setQuitOnLastWindowClosed(!settings.background());
    QObject::connect(&settings, &Settings::changed, app.data(), [&]() {
        app->setQuitOnLastWindowClosed(!settings.background());
    });

    // The QML is loaded also in the background, so sharing to the app works
    // (its ShareProvider is in QML); the window shows when the user opens it
    // Emoji pictures, when the user has turned them on in Settings (0.12.1)
    TwemojiManager twemoji;
    QScopedPointer<QQuickView> view;
    auto loadQml = [&]() {
        if (!view) {
            view.reset(SailfishApp::createView());
            view->engine()->setNetworkAccessManagerFactory(&networkFactory);
            view->engine()->addImageProvider(QStringLiteral("twemoji"), new TwemojiProvider(&twemoji));
            frameMeter.setWindow(view.data());
            QQmlContext *context = view->rootContext();
            context->setContextProperty(QStringLiteral("frameMeter"), &frameMeter);
            context->setContextProperty(QStringLiteral("account"), &account);
            context->setContextProperty(QStringLiteral("sync"), &sync);
            context->setContextProperty(QStringLiteral("conversations"), &conversations);
            context->setContextProperty(QStringLiteral("outbox"), &outbox);
            context->setContextProperty(QStringLiteral("files"), &files);
            context->setContextProperty(QStringLiteral("settings"), &settings);
            context->setContextProperty(QStringLiteral("twemoji"), &twemoji);
            context->setContextProperty(QStringLiteral("myAccount"), &myAccount);
            context->setContextProperty(QStringLiteral("notifier"), &notifier);
            context->setContextProperty(QStringLiteral("appService"), &service);
            context->setContextProperty(QStringLiteral("appVersion"), QStringLiteral(APP_VERSION));
            view->setSource(SailfishApp::pathToMainQml());
        }
    };
    loadQml();
    auto showWindow = [&]() {
        view->show();
        view->raise();
        view->requestActivate();
    };
    QObject::connect(&service, &AppService::showRequested, app.data(), showWindow);
    QObject::connect(&notifier, &Notifier::openRequested, app.data(), [&](const QString &token, bool reply) {
        showWindow();
        if (QObject *root = view->rootObject())
            QMetaObject::invokeMethod(root, "openConversation",
                                      Q_ARG(QVariant, token), Q_ARG(QVariant, reply));
    });
    // Answer on an incoming call (0.12): the call, on top of its chat
    QObject::connect(&notifier, &Notifier::callRequested, app.data(), [&](const QString &token) {
        showWindow();
        if (QObject *root = view->rootObject())
            QMetaObject::invokeMethod(root, "openCall", Q_ARG(QVariant, token));
    });
    if (!background)
        showWindow();
    const int result = app->exec();
    Store::instance().close();
    return result;
}
