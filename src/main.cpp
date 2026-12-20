// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QtQml>
#include <QQuickView>
#include <QScopedPointer>

#include <sailfishapp.h>

#include "account.h"
#include "authnetwork.h"
#include "chatmodel.h"
#include "files.h"
#include "framemeter.h"
#include "mentionsmodel.h"
#include "outbox.h"
#include "richtexthelper.h"
#include "settings.h"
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
    Settings settings;
    Account account;
    // The local database and keeping it up to date
    SyncEngine sync(&account);
    ConversationsModel conversations(&sync);
    // Sends what the user writes, also what was written offline
    Outbox outbox(&account, &sync);
    // Downloads, uploads and sharing of files
    Files files(&account);
    // Avatars are loaded by QML: with the account's login, only for its server
    AuthNetworkFactory networkFactory;

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->engine()->setNetworkAccessManagerFactory(&networkFactory);
    // How smoothly the window draws, for the scroll test (stop point 1)
    FrameMeter frameMeter;
    frameMeter.setWindow(view.data());
    view->rootContext()->setContextProperty(QStringLiteral("frameMeter"), &frameMeter);
    view->rootContext()->setContextProperty(QStringLiteral("account"), &account);
    view->rootContext()->setContextProperty(QStringLiteral("sync"), &sync);
    view->rootContext()->setContextProperty(QStringLiteral("conversations"), &conversations);
    view->rootContext()->setContextProperty(QStringLiteral("outbox"), &outbox);
    view->rootContext()->setContextProperty(QStringLiteral("files"), &files);
    view->rootContext()->setContextProperty(QStringLiteral("settings"), &settings);
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), QStringLiteral(APP_VERSION));
    view->setSource(SailfishApp::pathToMainQml());
    view->show();
    const int result = app->exec();
    Store::instance().close();
    return result;
}
