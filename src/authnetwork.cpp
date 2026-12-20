// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "authnetwork.h"

#include <QMutex>
#include <QMutexLocker>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QUrl>

namespace {
QMutex mutex;
QUrl serverUrl;
QByteArray authorization;

bool sameOrigin(const QUrl &a, const QUrl &b)
{
    return a.scheme() == b.scheme() && a.host() == b.host()
            && a.port(a.scheme() == QStringLiteral("https") ? 443 : 80)
               == b.port(b.scheme() == QStringLiteral("https") ? 443 : 80);
}

class AuthNetworkManager : public QNetworkAccessManager
{
public:
    using QNetworkAccessManager::QNetworkAccessManager;

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &original,
                                 QIODevice *outgoingData) override
    {
        QNetworkRequest request(original);
        {
            QMutexLocker lock(&mutex);
            if (!authorization.isEmpty() && sameOrigin(request.url(), serverUrl)) {
                request.setRawHeader("Authorization", authorization);
                request.setRawHeader("OCS-APIRequest", "true");
            }
        }
        return QNetworkAccessManager::createRequest(op, request, outgoingData);
    }
};
}

QNetworkAccessManager *AuthNetworkFactory::create(QObject *parent)
{
    return new AuthNetworkManager(parent);
}

void AuthNetworkFactory::setCredentials(const QString &server, const QString &loginName, const QString &password)
{
    QMutexLocker lock(&mutex);
    if (server.isEmpty() || password.isEmpty()) {
        serverUrl = QUrl();
        authorization.clear();
    } else {
        serverUrl = QUrl(server);
        authorization = "Basic " + (loginName + QLatin1Char(':') + password).toUtf8().toBase64();
    }
}
