// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "calendars.h"

#include "account.h"
#include "calendarformat.h"

#include <QBuffer>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QTimer>
#include <QUrl>

Q_LOGGING_CATEGORY(lcCalendar, "fjordmeet.calendar", QtInfoMsg)

Calendars::Calendars(QObject *parent)
    : QObject(parent)
{
    QTimer::singleShot(0, this, &Calendars::refresh);
}

void Calendars::refresh()
{
    Account *account = Account::current();
    if (!account || !account->loggedIn() || m_loading)
        return;
    m_loading = true;
    m_error.clear();
    emit changed();
    const QString path = QStringLiteral("/remote.php/dav/calendars/")
            + QString::fromLatin1(QUrl::toPercentEncoding(account->userId())) + QLatin1Char('/');
    QNetworkRequest request = account->apiRequest(path);
    request.setRawHeader("Depth", "1");
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/xml; charset=utf-8"));
    // Qt 5.6 takes a body for a custom verb only from a QIODevice
    QBuffer *body = new QBuffer;
    body->setData(CalendarFormat::calendarsQuery());
    body->open(QIODevice::ReadOnly);
    QNetworkReply *reply = account->network()->sendCustomRequest(request, "PROPFIND", body);
    body->setParent(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_loading = false;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status != 207) {
            m_error = status == 0 ? reply->errorString() : QString::number(status);
            qCInfo(lcCalendar) << "calendars failed:" << m_error;
            emit changed();
            return;
        }
        m_list.clear();
        for (const CalendarFormat::Calendar &c : CalendarFormat::calendars(reply->readAll())) {
            m_list << QVariantMap { { QStringLiteral("uri"), c.uri }, { QStringLiteral("name"), c.name },
                                    { QStringLiteral("color"), c.color } };
        }
        qCInfo(lcCalendar) << "calendars:" << m_list.size();
        emit changed();
    });
}
