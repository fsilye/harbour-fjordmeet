// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_AUTHNETWORK_H
#define FJORDMEET_AUTHNETWORK_H

#include <QQmlNetworkAccessManagerFactory>
#include <QString>

// QML loads pictures (avatars) itself. This factory gives QML a network
// manager that adds the account's login to requests for the account's
// server, and to no other host.
class AuthNetworkFactory : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager *create(QObject *parent) override;

    // Called by Account when it logs in or out. Safe from any thread.
    static void setCredentials(const QString &server, const QString &loginName, const QString &password);
};

#endif
