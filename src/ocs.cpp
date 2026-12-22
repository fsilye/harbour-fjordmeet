// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ocs.h"
#include "account.h"

#include <QBuffer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QPointer>
#include <QUrl>

namespace Ocs {

namespace {
void sendBody(QObject *context, const QByteArray &verb, const QString &path,
              const QByteArray &body, const QString &type, Done done);
}

void send(QObject *context, const QByteArray &verb, const QString &path,
          const QVariantMap &params, Done done)
{
    sendBody(context, verb, path, form(params), QStringLiteral("application/x-www-form-urlencoded"), done);
}

void sendJson(QObject *context, const QByteArray &verb, const QString &path,
              const QJsonObject &body, Done done)
{
    sendBody(context, verb, path, QJsonDocument(body).toJson(QJsonDocument::Compact),
             QStringLiteral("application/json"), done);
}

namespace {
void sendBody(QObject *context, const QByteArray &verb, const QString &path,
              const QByteArray &body, const QString &type, Done done)
{
    Account *account = Account::current();
    if (!account || !account->loggedIn()) {
        done(0, QJsonValue(), QStringLiteral("not logged in"));
        return;
    }
    QString target = path;
    if (verb == "GET" && !body.isEmpty())
        target += (path.contains(QLatin1Char('?')) ? QLatin1Char('&') : QLatin1Char('?')) + QString::fromLatin1(body);
    QNetworkRequest request = account->apiRequest(target);
    QNetworkReply *reply;
    if (verb == "GET") {
        reply = account->network()->get(request);
    } else if (body.isEmpty()) {
        reply = account->network()->sendCustomRequest(request, verb);
    } else {
        // Qt 5.6 takes a body for custom verbs only as a device
        request.setHeader(QNetworkRequest::ContentTypeHeader, type);
        QBuffer *buffer = new QBuffer;
        buffer->setData(body);
        buffer->open(QIODevice::ReadOnly);
        reply = account->network()->sendCustomRequest(request, verb, buffer);
        buffer->setParent(reply);
    }
    QPointer<QObject> guard(context);
    QObject::connect(reply, &QNetworkReply::finished, context, [guard, reply, done]() {
        reply->deleteLater();
        if (!guard)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject ocs = QJsonDocument::fromJson(reply->readAll()).object()
                .value(QStringLiteral("ocs")).toObject();
        const QJsonValue data = ocs.value(QStringLiteral("data"));
        QString detail;
        if (!ok(status)) {
            // Talk names the problem in data.error ("owner", "room"), Nextcloud in meta.message
            detail = data.toObject().value(QStringLiteral("error")).toString();
            if (detail.isEmpty())
                detail = ocs.value(QStringLiteral("meta")).toObject().value(QStringLiteral("message")).toString();
            const QString code = status == 0 ? reply->errorString() : QString::number(status);
            detail = detail.isEmpty() ? code : code + QStringLiteral(": ") + detail;
        }
        done(status, data, detail);
    });
}
}

}
