// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "myaccount.h"

#include "account.h"
#include "notifier.h"
#include "ocs.h"
#include "settings.h"
#include "statusformat.h"

#include <QBuffer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>

Q_LOGGING_CATEGORY(lcAccount, "fjordmeet.account", QtInfoMsg)

namespace {
QString statusApi(const QString &path)
{
    return QStringLiteral("/ocs/v2.php/apps/user_status/api/v1/") + path;
}
}

MyAccount::MyAccount(Account *account, Notifier *notifier, Settings *settings, QObject *parent)
    : QObject(parent)
    , m_account(account)
    , m_notifier(notifier)
    , m_settings(settings)
{
    m_calendarTimer.setInterval(5 * 60 * 1000);
    connect(&m_calendarTimer, &QTimer::timeout, this, [this]() { refresh(); });
    connect(settings, &Settings::changed, this, &MyAccount::followCalendar);
    connect(account, &Account::stateChanged, this, &MyAccount::followCalendar);
    connect(account, &Account::accountChanged, this, &MyAccount::followCalendar);
    connect(account, &Account::stateChanged, this, [this]() {
        if (m_account->loggedIn())
            refresh();
        else
            reset();
    });
    // Do not disturb from Settings, or the status in the notifications' answers
    connect(notifier, &Notifier::userStatusSeen, this, [this](const QString &status) {
        if (status != m_status && !status.isEmpty()) {
            m_status = status;
            emit statusChanged();
        }
    });
    m_heartbeat.setInterval(5 * 60 * 1000);
    connect(&m_heartbeat, &QTimer::timeout, this, &MyAccount::heartbeat);
    auto follow = [this]() {
        const bool front = qApp->applicationState() == Qt::ApplicationActive && m_account->loggedIn()
                && m_account->hasUserStatus();
        if (front && !m_heartbeat.isActive()) {
            m_heartbeat.start();
            heartbeat();
        } else if (!front) {
            m_heartbeat.stop();
        }
    };
    connect(qApp, &QGuiApplication::applicationStateChanged, this, follow);
    connect(account, &Account::stateChanged, this, follow);
    if (account->loggedIn())
        refresh();
    followCalendar();
}

bool MyAccount::isCalendarMessage(const QString &messageId)
{
    return messageId == QLatin1String("meeting") || messageId == QLatin1String("busy-tentative");
}

void MyAccount::followCalendar()
{
    const bool on = m_settings->calendarStatus() && m_account->loggedIn() && m_account->hasUserStatus();
    if (on && !m_calendarTimer.isActive()) {
        qCInfo(lcAccount) << "status from the calendar: on";
        m_calendarTimer.start();
        refresh();
    } else if (!on && m_calendarTimer.isActive()) {
        qCInfo(lcAccount) << "status from the calendar: off";
        m_calendarTimer.stop();
    }
}

void MyAccount::heartbeat()
{
    if (!m_account->loggedIn() || !m_account->hasUserStatus())
        return;
    Ocs::send(this, "PUT", statusApi(QStringLiteral("heartbeat")),
              QVariantMap { { QStringLiteral("status"), QStringLiteral("online") } },
              [this](int code, const QJsonValue &data, const QString &) {
        qCInfo(lcAccount) << "heartbeat" << code;
        // 200 with the status when it is automatic; 204 when the user chose one
        if (code == 200 && data.isObject() && data.toObject().contains(QStringLiteral("status")))
            read(data.toObject());
    });
}

void MyAccount::reset()
{
    m_status.clear();
    m_icon.clear();
    m_message.clear();
    m_messageId.clear();
    m_clearAt = QDateTime();
    m_predefined.clear();
    m_email.clear();
    m_used = m_total = m_talkFolderSize = -1;
    emit statusChanged();
    emit predefinedChanged();
    emit detailsChanged();
}

void MyAccount::begin()
{
    if (m_pending++ == 0)
        emit busyChanged();
}

void MyAccount::end(int status, const QString &detail)
{
    if (!Ocs::ok(status) && status != 404)
        setError(detail.isEmpty() ? QString::number(status) : detail);
    if (--m_pending == 0)
        emit busyChanged();
}

void MyAccount::setError(const QString &error)
{
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

void MyAccount::read(const QJsonObject &data, bool withStatus)
{
    if (withStatus)
        m_status = data.value(QStringLiteral("status")).toString();
    m_icon = data.value(QStringLiteral("icon")).toString();
    m_message = data.value(QStringLiteral("message")).toString();
    m_messageId = data.value(QStringLiteral("messageId")).toString();
    const qint64 clearAt = qint64(data.value(QStringLiteral("clearAt")).toDouble());
    m_clearAt = clearAt > 0 ? QDateTime::fromMSecsSinceEpoch(clearAt * 1000) : QDateTime();
    emit statusChanged();
    if (withStatus)
        m_notifier->serverStatusIs(m_status);
}

void MyAccount::refresh(bool details)
{
    if (!m_account->loggedIn() || !m_account->hasUserStatus())
        return;
    setError(QString());
    begin();
    Ocs::send(this, "GET", statusApi(QStringLiteral("user_status")), QVariantMap(),
              [this](int status, const QJsonValue &data, const QString &detail) {
        if (Ocs::ok(status))
            read(data.toObject());
        // 404: no status set yet, so the server's automatic one (online)
        else if (status == 404 && m_status.isEmpty()) {
            m_status = QStringLiteral("online");
            emit statusChanged();
        }
        end(status, detail);
    });
    if (!details)
        return;
    begin();
    Ocs::send(this, "GET", statusApi(QStringLiteral("predefined_statuses")), QVariantMap(),
              [this](int status, const QJsonValue &data, const QString &detail) {
        if (Ocs::ok(status)) {
            m_predefined.clear();
            for (const QJsonValue &value : data.toArray()) {
                const QJsonObject p = value.toObject();
                // Talk's "In a call" is set by Talk itself
                if (p.value(QStringLiteral("visible")).isBool() && !p.value(QStringLiteral("visible")).toBool())
                    continue;
                m_predefined << QVariantMap {
                    { QStringLiteral("id"), p.value(QStringLiteral("id")).toString() },
                    { QStringLiteral("icon"), p.value(QStringLiteral("icon")).toString() },
                    { QStringLiteral("message"), p.value(QStringLiteral("message")).toString() },
                    { QStringLiteral("clearKind"), StatusFormat::kindOf(p.value(QStringLiteral("clearAt"))) } };
            }
            emit predefinedChanged();
        }
        end(status, detail);
    });
    begin();
    Ocs::send(this, "GET", QStringLiteral("/ocs/v2.php/cloud/user"), QVariantMap(),
              [this](int status, const QJsonValue &data, const QString &detail) {
        if (Ocs::ok(status)) {
            const QJsonObject user = data.toObject();
            m_email = user.value(QStringLiteral("email")).toString();
            StatusFormat::quota(user.value(QStringLiteral("quota")).toObject(), &m_used, &m_total);
            emit detailsChanged();
        }
        end(status, detail);
    });
    fetchTalkFolder();
}

// The size of the folder Talk keeps shared files in (WebDAV oc:size)
void MyAccount::fetchTalkFolder()
{
    QString folder = m_account->attachmentsFolder();
    if (folder.isEmpty())
        folder = QStringLiteral("/Talk");
    QString path = QStringLiteral("/remote.php/dav/files/")
            + QString::fromLatin1(QUrl::toPercentEncoding(m_account->userId()));
    for (const QString &part : folder.split(QLatin1Char('/'), QString::SkipEmptyParts))
        path += QLatin1Char('/') + QString::fromLatin1(QUrl::toPercentEncoding(part));
    QNetworkRequest request = m_account->apiRequest(path);
    request.setRawHeader("Depth", "0");
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/xml"));
    // Qt 5.6 takes a body for a custom verb only from a QIODevice
    QBuffer *body = new QBuffer(this);
    body->setData("<?xml version=\"1.0\"?><d:propfind xmlns:d=\"DAV:\" xmlns:oc=\"http://owncloud.org/ns\">"
                  "<d:prop><oc:size/></d:prop></d:propfind>");
    body->open(QIODevice::ReadOnly);
    QNetworkReply *reply = m_account->network()->sendCustomRequest(request, "PROPFIND", body);
    body->setParent(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // 404: no file shared yet, so nothing there
        const qint64 size = status == 207 ? StatusFormat::davSize(reply->readAll()) : (status == 404 ? 0 : -1);
        qCInfo(lcAccount) << "talk folder:" << status << size;
        if (size != m_talkFolderSize) {
            m_talkFolderSize = size;
            emit detailsChanged();
        }
    });
}

void MyAccount::setStatus(const QString &status)
{
    if (!m_account->loggedIn())
        return;
    setError(QString());
    begin();
    Ocs::send(this, "PUT", statusApi(QStringLiteral("user_status/status")),
              QVariantMap { { QStringLiteral("statusType"), status } },
              [this, status](int code, const QJsonValue &data, const QString &detail) {
        qCInfo(lcAccount) << "status" << status << code << detail;
        if (Ocs::ok(code)) {
            // Only the status: the message in this answer may be from
            // before a message change sent at the same time
            const QString now = data.toObject().value(QStringLiteral("status")).toString();
            m_status = now.isEmpty() ? status : now;
            emit statusChanged();
            m_notifier->serverStatusIs(m_status);
            emit saved();
        }
        end(code, detail);
    });
}

void MyAccount::setMessage(const QString &icon, const QString &message, const QString &clearKind)
{
    if (!m_account->loggedIn())
        return;
    QVariantMap params { { QStringLiteral("message"), message } };
    if (!icon.isEmpty())
        params.insert(QStringLiteral("statusIcon"), icon);
    const QDateTime clearAt = StatusFormat::clearAt(clearKind, QDateTime::currentDateTime());
    if (clearAt.isValid())
        params.insert(QStringLiteral("clearAt"), QString::number(clearAt.toMSecsSinceEpoch() / 1000));
    setError(QString());
    begin();
    Ocs::send(this, "PUT", statusApi(QStringLiteral("user_status/message/custom")), params,
              [this](int code, const QJsonValue &data, const QString &detail) {
        qCInfo(lcAccount) << "custom message" << code << detail;
        if (Ocs::ok(code)) {
            read(data.toObject(), false);
            emit saved();
        }
        end(code, detail);
    });
}

void MyAccount::setPredefined(const QString &id, const QString &clearKind)
{
    if (!m_account->loggedIn())
        return;
    QVariantMap params { { QStringLiteral("messageId"), id } };
    const QDateTime clearAt = StatusFormat::clearAt(clearKind, QDateTime::currentDateTime());
    if (clearAt.isValid())
        params.insert(QStringLiteral("clearAt"), QString::number(clearAt.toMSecsSinceEpoch() / 1000));
    setError(QString());
    begin();
    Ocs::send(this, "PUT", statusApi(QStringLiteral("user_status/message/predefined")), params,
              [this](int code, const QJsonValue &data, const QString &detail) {
        qCInfo(lcAccount) << "predefined message" << code << detail;
        if (Ocs::ok(code)) {
            read(data.toObject(), false);
            emit saved();
        }
        end(code, detail);
    });
}

void MyAccount::clearMessage()
{
    if (!m_account->loggedIn())
        return;
    setError(QString());
    begin();
    Ocs::send(this, "DELETE", statusApi(QStringLiteral("user_status/message")), QVariantMap(),
              [this](int code, const QJsonValue &, const QString &detail) {
        qCInfo(lcAccount) << "message cleared" << code;
        if (Ocs::ok(code)) {
            m_icon.clear();
            m_message.clear();
            m_messageId.clear();
            m_clearAt = QDateTime();
            emit statusChanged();
            emit saved();
        }
        end(code, detail);
    });
}
