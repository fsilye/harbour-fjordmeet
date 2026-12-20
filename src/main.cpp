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
    Account account;

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("account"), &account);
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), QStringLiteral(APP_VERSION));
    view->setSource(SailfishApp::pathToMainQml());
    view->show();
    return app->exec();
}
