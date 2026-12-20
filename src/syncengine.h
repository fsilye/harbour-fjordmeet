// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_SYNCENGINE_H
#define FJORDMEET_SYNCENGINE_H

#include <QDateTime>
#include <QObject>

class Account;
class QNetworkConfigurationManager;
class QNetworkReply;

// Brings the local database up to date with the server. In 0.3 that is
// the conversation list (GET v4/room with the users' statuses); it is
// fetched at start, when the app comes back to the front after a minute,
// when the network returns and when the user pulls down. Every request is
// logged (category fjordmeet.sync) with its answer.
class SyncEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool online READ online NOTIFY onlineChanged)
    Q_PROPERTY(bool syncing READ syncing NOTIFY syncingChanged)
    Q_PROPERTY(QDateTime lastSync READ lastSync NOTIFY lastSyncChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)
    // The server could not be reached the last time: showing stored data
    Q_PROPERTY(bool offline READ offline NOTIFY offlineChanged)

public:
    enum Error { NoError, NetworkError, ServerError };
    Q_ENUM(Error)

    explicit SyncEngine(Account *account, QObject *parent = nullptr);
    static SyncEngine *instance() { return s_instance; }

    bool online() const;
    bool syncing() const { return m_reply != nullptr; }
    QDateTime lastSync() const { return m_lastSync; }
    Error error() const { return m_error; }
    QString errorDetail() const { return m_errorDetail; }
    bool offline() const { return !online() || m_error == NetworkError; }

    // The conversation list
    Q_INVOKABLE void syncAll();
    // Syncs when the last sync is older than a minute (the app was opened)
    Q_INVOKABLE void syncIfStale();

signals:
    void onlineChanged();
    void syncingChanged();
    void lastSyncChanged();
    void errorChanged();
    void offlineChanged();
    void conversationsChanged();   // the conversations in the database changed
    void storeReset();             // the database was opened or removed

private:
    void accountStateChanged();
    void openStore();
    void setError(Error error, const QString &detail);

    static SyncEngine *s_instance;
    Account *m_account;
    QNetworkConfigurationManager *m_network;
    QNetworkReply *m_reply = nullptr;
    int m_generation = 0;
    QDateTime m_lastSync;
    Error m_error = NoError;
    QString m_errorDetail;
    bool m_wasOffline = false;
};

#endif
