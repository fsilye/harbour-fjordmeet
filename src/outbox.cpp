// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "outbox.h"
#include "account.h"
#include "syncengine.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>
#include <QUuid>

Q_LOGGING_CATEGORY(lcOutbox, "fjordmeet.outbox", QtInfoMsg)

namespace {
const int RetryMs[] = { 3000, 10000, 30000, 60000 };

QString chatPath(const QString &token)
{
    return QStringLiteral("/ocs/v2.php/apps/spreed/api/v1/chat/")
            + QString::fromLatin1(QUrl::toPercentEncoding(token));
}

QJsonObject ocsData(QNetworkReply *reply)
{
    return QJsonDocument::fromJson(reply->readAll()).object()
            .value(QStringLiteral("ocs")).toObject().value(QStringLiteral("data")).toObject();
}
}

Outbox *Outbox::s_instance = nullptr;

Outbox::Outbox(Account *account, SyncEngine *sync, QObject *parent)
    : QObject(parent)
    , m_account(account)
    , m_sync(sync)
{
    s_instance = this;
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &Outbox::trySend);
    connect(sync, &SyncEngine::onlineChanged, this, [this]() {
        if (m_sync->online()) {
            m_failures = 0;
            m_retry.stop();
            trySend();
        }
    });
    connect(sync, &SyncEngine::storeReset, this, [this]() {
        emit changed();
        trySend();
    });
    connect(account, &Account::stateChanged, this, &Outbox::trySend);
}

int Outbox::waiting() const
{
    int count = 0;
    for (const Store::Outgoing &m : Store::instance().outbox()) {
        if (!m.failed)
            ++count;
    }
    return count;
}

QString Outbox::send(const QString &token, const QString &text, qint64 replyTo,
                     const QString &parentActor, const QString &parentText)
{
    Store::Outgoing m;
    // Talk wants a SHA-256 in hex; any unique value will do
    m.referenceId = QString::fromLatin1(QCryptographicHash::hash(
            QUuid::createUuid().toByteArray() + QByteArray::number(QDateTime::currentMSecsSinceEpoch()),
            QCryptographicHash::Sha256).toHex());
    m.token = token;
    m.text = text;
    m.replyTo = replyTo;
    m.parentActor = parentActor;
    m.parentText = parentText;
    m.created = QDateTime::currentMSecsSinceEpoch();
    Store::instance().addOutgoing(m);
    qCInfo(lcOutbox) << token << "queued" << m.referenceId.left(8);
    emit queued(token, m.referenceId);
    emit changed();
    trySend();
    return m.referenceId;
}

void Outbox::retry(const QString &referenceId)
{
    for (Store::Outgoing m : Store::instance().outbox()) {
        if (m.referenceId == referenceId && m.failed) {
            m.failed = false;
            m.error.clear();
            Store::instance().updateOutgoing(m);
            emit queued(m.token, m.referenceId);
            emit changed();
        }
    }
    m_failures = 0;
    trySend();
}

void Outbox::discard(const QString &referenceId)
{
    for (const Store::Outgoing &m : Store::instance().outbox()) {
        if (m.referenceId == referenceId) {
            if (m_reply && m_reply->property("referenceId").toString() == referenceId)
                return;   // on its way: too late to take back
            Store::instance().removeOutgoing(referenceId);
            emit discarded(m.token, referenceId);
            emit changed();
        }
    }
}

void Outbox::later()
{
    const int delay = RetryMs[qMin(m_failures, int(sizeof(RetryMs) / sizeof(RetryMs[0])) - 1)];
    ++m_failures;
    qCInfo(lcOutbox) << "trying again in" << delay << "ms";
    m_retry.start(delay);
}

void Outbox::trySend()
{
    if (m_reply || m_retry.isActive() || !m_account->loggedIn() || !Store::instance().isOpen())
        return;
    // Tried also when the phone says it is offline: that is not always
    // right, and a failed try only costs a check before the next one.
    // The network's return starts the next try at once.
    for (const Store::Outgoing &m : Store::instance().outbox()) {
        if (m.failed)
            continue;
        if (m.attempts > 0)
            verify(m);
        else
            post(m);
        return;
    }
}

void Outbox::finishedOne()
{
    m_failures = 0;
    emit changed();
    trySend();
}

// An earlier send got no clear answer: did it arrive?
void Outbox::verify(Store::Outgoing message)
{
    qCInfo(lcOutbox) << message.token << "checking whether" << message.referenceId.left(8) << "arrived";
    m_reply = m_account->network()->get(m_account->apiRequest(chatPath(message.token)
            + QStringLiteral("?format=json&lookIntoFuture=0&limit=100&setReadMarker=0")));
    m_reply->setProperty("referenceId", message.referenceId);
    QNetworkReply *reply = m_reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, message]() {
        reply->deleteLater();
        m_reply = nullptr;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200 || status == 304) {
            const QJsonArray messages = QJsonDocument::fromJson(reply->readAll()).object()
                    .value(QStringLiteral("ocs")).toObject().value(QStringLiteral("data")).toArray();
            for (const QJsonValue &value : messages) {
                const QJsonObject m = value.toObject();
                if (m.value(QStringLiteral("referenceId")).toString() == message.referenceId) {
                    qCInfo(lcOutbox) << message.token << message.referenceId.left(8) << "had arrived";
                    complete(message, m);
                    return;
                }
            }
            post(message);
        } else if (status == 404 || status == 403 || status == 412) {
            Store::Outgoing m = message;
            m.failed = true;
            m.error = QString::number(status);
            Store::instance().updateOutgoing(m);
            emit failed(m.token, m.referenceId);
            finishedOne();
        } else {
            later();
        }
    });
}

void Outbox::post(Store::Outgoing message)
{
    // Counted before sending: if the answer is lost, the next try checks first
    ++message.attempts;
    Store::instance().updateOutgoing(message);
    QNetworkRequest request = m_account->apiRequest(chatPath(message.token) + QStringLiteral("?format=json"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    QByteArray body = "message=" + QUrl::toPercentEncoding(message.text)
            + "&referenceId=" + QUrl::toPercentEncoding(message.referenceId);
    if (message.replyTo > 0)
        body += "&replyTo=" + QByteArray::number(message.replyTo);
    m_reply = m_account->network()->post(request, body);
    m_reply->setProperty("referenceId", message.referenceId);
    qCInfo(lcOutbox) << message.token << "sending" << message.referenceId.left(8) << "attempt" << message.attempts;
    QNetworkReply *reply = m_reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, message]() {
        reply->deleteLater();
        m_reply = nullptr;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 201 || status == 200) {
            complete(message, ocsData(reply));
            return;
        }
        if (status == 0 || status == 429 || status >= 500) {
            // No clear answer, too many messages, or the server's trouble: later
            qCInfo(lcOutbox) << message.token << message.referenceId.left(8) << "no answer" << status
                             << reply->errorString();
            later();
            return;
        }
        // 400 bad, 403 read-only or not allowed, 404 gone, 412 lobby, 413 too long
        qCInfo(lcOutbox) << message.token << message.referenceId.left(8) << "refused" << status;
        Store::Outgoing m = message;
        m.failed = true;
        m.error = QString::number(status);
        Store::instance().updateOutgoing(m);
        emit failed(m.token, m.referenceId);
        finishedOne();
    });
}

void Outbox::complete(const Store::Outgoing &message, const QJsonObject &stored)
{
    Store::instance().removeOutgoing(message.referenceId);
    if (!stored.isEmpty())
        Store::instance().saveMessages(message.token, QJsonArray{ stored });
    qCInfo(lcOutbox) << message.token << "sent" << message.referenceId.left(8);
    emit sent(message.token, message.referenceId, stored);
    finishedOne();
}

void Outbox::sendText(const QString &token, const QString &text)
{
    const QString trimmed = text.trimmed();
    if (token.isEmpty() || trimmed.isEmpty())
        return;
    send(token, trimmed, 0, QString(), QString());
}
