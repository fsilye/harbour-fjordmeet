// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_OUTBOX_H
#define FJORDMEET_OUTBOX_H

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include "store.h"

class Account;
class SyncEngine;
class QNetworkReply;

// Sends the user's messages, one at a time and in order, also when they
// were written offline (stop point 2). Every message is first kept in the
// database with a referenceId of its own, which the server repeats in the
// sent message. If a send gets no clear answer (the network dropped), the
// next try first looks for that referenceId in the conversation and only
// sends again if it is not there, so nothing arrives twice.
// Log category fjordmeet.outbox.
class Outbox : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int waiting READ waiting NOTIFY changed)

public:
    Outbox(Account *account, SyncEngine *sync, QObject *parent = nullptr);
    static Outbox *instance() { return s_instance; }

    int waiting() const;

    // Puts a message in the outbox and sends it as soon as possible;
    // returns its referenceId
    QString send(const QString &token, const QString &text, qint64 replyTo,
                 const QString &parentActor, const QString &parentText);
    // Text shared to the app from another app (0.7)
    Q_INVOKABLE void sendText(const QString &token, const QString &text);
    Q_INVOKABLE void retry(const QString &referenceId);
    Q_INVOKABLE void discard(const QString &referenceId);

signals:
    void changed();
    void queued(const QString &token, const QString &referenceId);
    // message: the message as the server stored it
    void sent(const QString &token, const QString &referenceId, const QJsonObject &message);
    void failed(const QString &token, const QString &referenceId);
    void discarded(const QString &token, const QString &referenceId);

private:
    void trySend();
    void post(Store::Outgoing message);
    void verify(Store::Outgoing message);
    void complete(const Store::Outgoing &message, const QJsonObject &stored);
    void later();
    void finishedOne();

    static Outbox *s_instance;
    Account *m_account;
    SyncEngine *m_sync;
    QPointer<QNetworkReply> m_reply;
    QTimer m_retry;
    int m_failures = 0;
};

#endif
