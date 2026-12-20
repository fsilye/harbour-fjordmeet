// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "syncengine.h"
#include "account.h"
#include "store.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkConfigurationManager>
#include <QNetworkReply>

Q_LOGGING_CATEGORY(lcSync, "fjordmeet.sync", QtInfoMsg)

namespace {
const QString TalkApi = QStringLiteral("/ocs/v2.php/apps/spreed/api");
const QString MetaLastSync = QStringLiteral("lastSync");
const qint64 StaleAfter = 60;   // seconds
}

SyncEngine *SyncEngine::s_instance = nullptr;

SyncEngine::SyncEngine(Account *account, QObject *parent)
    : QObject(parent)
    , m_account(account)
    , m_network(new QNetworkConfigurationManager(this))
{
    s_instance = this;
    m_wasOffline = offline();
    connect(account, &Account::stateChanged, this, &SyncEngine::accountStateChanged);
    connect(m_network, &QNetworkConfigurationManager::onlineStateChanged, this, [this](bool isOnline) {
        qCInfo(lcSync) << "network" << (isOnline ? "online" : "offline");
        emit onlineChanged();
        if (offline() != m_wasOffline) {
            m_wasOffline = offline();
            emit offlineChanged();
        }
        if (isOnline)
            syncAll();   // back online: catch up
    });
    // The stored account is known before its password has been read: open
    // its database at once, so the conversations show straight away
    if (!account->server().isEmpty())
        openStore();
}

bool SyncEngine::online() const
{
    return m_network->isOnline();
}

void SyncEngine::openStore()
{
    if (Store::instance().open(m_account->server(), m_account->loginName())) {
        m_lastSync = QDateTime::fromString(Store::instance().meta(MetaLastSync), Qt::ISODate);
        emit lastSyncChanged();
        emit storeReset();
    }
}

void SyncEngine::accountStateChanged()
{
    switch (m_account->state()) {
    case Account::LoggedIn:
        openStore();
        syncAll();
        break;
    case Account::LoggedOut:
        ++m_generation;
        if (m_reply) {
            m_reply->abort();
            m_reply = nullptr;
        }
        Store::instance().remove();
        m_lastSync = QDateTime();
        setError(NoError, QString());
        emit syncingChanged();
        emit lastSyncChanged();
        emit storeReset();
        break;
    default:
        break;
    }
}

void SyncEngine::setError(Error error, const QString &detail)
{
    if (m_error != error || m_errorDetail != detail) {
        m_error = error;
        m_errorDetail = detail;
        emit errorChanged();
    }
    if (offline() != m_wasOffline) {
        m_wasOffline = offline();
        emit offlineChanged();
    }
}

void SyncEngine::syncIfStale()
{
    if (!m_lastSync.isValid() || m_lastSync.secsTo(QDateTime::currentDateTimeUtc()) > StaleAfter)
        syncAll();
}

void SyncEngine::syncAll()
{
    if (!m_account->loggedIn() || !Store::instance().isOpen() || m_reply)
        return;
    const int generation = m_generation;
    // includeStatus: the user status (online, away, do not disturb) in one-to-one conversations
    m_reply = m_account->network()->get(m_account->apiRequest(
            TalkApi + QStringLiteral("/v4/room?format=json&includeStatus=true")));
    emit syncingChanged();
    QNetworkReply *reply = m_reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        m_reply = nullptr;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200) {
            const QByteArray body = reply->readAll();
            const QJsonArray rooms = QJsonDocument::fromJson(body).object()
                    .value(QStringLiteral("ocs")).toObject().value(QStringLiteral("data")).toArray();
            Store::instance().saveConversations(rooms, m_account->userId());
            qCInfo(lcSync) << "conversations: 200," << rooms.size() << "conversations,"
                           << body.size() << "bytes";
            setError(NoError, QString());
            m_lastSync = QDateTime::currentDateTimeUtc();
            Store::instance().setMeta(MetaLastSync, m_lastSync.toString(Qt::ISODate));
            emit lastSyncChanged();
            emit conversationsChanged();
        } else if (status == 0) {
            qCInfo(lcSync) << "conversations: failed" << reply->errorString();
            setError(NetworkError, reply->errorString());
        } else {
            qCInfo(lcSync) << "conversations: failed" << status;
            setError(ServerError, QString::number(status));
        }
        emit syncingChanged();
    });
}
