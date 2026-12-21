// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_NOTIFIER_H
#define FJORDMEET_NOTIFIER_H

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QNetworkReply>
#include <QObject>
#include <QSet>
#include <QPointer>
#include <QTimer>

class Account;
class BackgroundActivity;
class Ringer;
class Notification;
class QWebSocket;
class Settings;

// Notifications on the phone for Talk's notifications on the server (0.8):
// one per conversation, with the newest message and how many there are,
// "Reply" (text in the notification where the phone has it) and a tap that
// opens the conversation. They go away when read, here or elsewhere.
//
// It asks the server's notifications API when notify_push says there is
// something new (a websocket, when the server has it), and else every few
// minutes, woken by the system's heartbeat (keepalive) so the phone may
// sleep in between. Only while notifications are on and logged in.
//
// Incoming calls (0.12): a new call notification for a conversation that
// has a call the user is not in rings (ngfd's voip_ringtone) with a
// notification "Answer" / "Decline", for 45 seconds, until the call ends or
// is answered elsewhere. Answer opens the call; Decline removes the
// notification on the server too. Not in do not disturb.
// Context property "notifier". Log category fjordmeet.notify.
class Notifier : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY statusChanged)
    // The server's push (notify_push) is connected: notifications come at once
    Q_PROPERTY(bool pushConnected READ pushConnected NOTIFY statusChanged)
    Q_PROPERTY(QDateTime lastCheck READ lastCheck NOTIFY statusChanged)
    // Why the last check failed (HTTP status or network error), else empty
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    // Do not disturb is on, here or in the user's status on the server
    Q_PROPERTY(bool quiet READ quiet NOTIFY statusChanged)
    // The call the user is in now, in the app (0.13): for the cover
    Q_PROPERTY(QString callToken READ callToken NOTIFY callChanged)
    Q_PROPERTY(QString callName READ callName NOTIFY callChanged)
    Q_PROPERTY(QDateTime callStart READ callStart NOTIFY callChanged)
    Q_PROPERTY(bool callVideo READ callVideo NOTIFY callChanged)
    // The conversation on screen: no notification for it while the app is in front
    Q_PROPERTY(QString shownToken READ shownToken WRITE setShownToken NOTIFY shownTokenChanged)
    // The conversation whose call rings now, else empty (0.12)
    Q_PROPERTY(QString ringingToken READ ringingToken NOTIFY ringingChanged)

public:
    Notifier(Account *account, Settings *settings, QObject *parent = nullptr);
    ~Notifier();

    bool active() const { return m_active; }
    bool pushConnected() const { return m_pushConnected; }
    QDateTime lastCheck() const { return m_lastCheck; }
    QString error() const { return m_error; }
    bool quiet() const;
    QString shownToken() const { return m_shownToken; }
    QString ringingToken() const { return m_ringingToken; }
    QString callToken() const { return m_callToken; }
    QString callName() const { return m_callName; }
    QDateTime callStart() const { return m_callStart; }
    bool callVideo() const { return m_callVideo; }
    // From the call page: it opened, it closed
    Q_INVOKABLE void callStarted(const QString &token, const QString &name, bool video);
    Q_INVOKABLE void callEnded(const QString &token);
    // From the cover: leave the call (the call page closes itself)
    Q_INVOKABLE void requestHangup() { emit hangupRequested(); }

    // Stops the ringing (e.g. the call was opened in the app)
    Q_INVOKABLE void stopRinging();
    void setShownToken(const QString &token);

    // Asks the server now
    Q_INVOKABLE void check();

    // From the D-Bus service: a notification's action
    void action(const QString &token, const QString &mode, const QString &text);

    // The user's status on the server is now this (set on the account page,
    // or seen in an answer): do not disturb follows it, without sending
    // it back (0.12.4)
    void serverStatusIs(const QString &status);

    // For tests: the conversation a notification belongs to ("token/123" -> "token")
    static QString tokenOf(const QString &objectId);

signals:
    void statusChanged();
    void shownTokenChanged();
    // Open the conversation; reply: with the text field ready
    void openRequested(const QString &token, bool reply);
    // Text written in a notification, to send
    void replyRequested(const QString &token, const QString &text);
    // Answer was tapped: open the call (0.12)
    void callRequested(const QString &token);
    void ringingChanged();
    void callChanged();
    void hangupRequested();
    // The user's status as the server or the app just set it (0.12.4)
    void userStatusSeen(const QString &status);

private:
    struct Group {
        QString token;
        qint64 newestId = 0;
        int count = 0;
        QString summary;
        QString body;
        QDateTime time;
        bool call = false;
        qint64 callId = 0;     // the newest call notification in it
        QString caller;        // who calls, from the call notification
    };

    void update();
    void scheduleNext();
    void processed(const QList<Group> &groups, qint64 newestId);
    void show(const Group &group, bool loud);
    void checkCall(const Group &group, bool loud);
    void startRinging(const Group &group);
    void watchCall();
    void withdraw(const QString &token);
    void markRead(const QString &token);
    void sendStatus();
    void connectPush();
    void disconnectPush();
    void pushMessage(const QString &message);
    void setError(const QString &error);
    QString conversationName(const QString &token) const;

    Account *m_account;
    Settings *m_settings;
    BackgroundActivity *m_activity;
    QWebSocket *m_socket = nullptr;
    QTimer m_reconnect;
    QTimer m_soon;          // a push may come in bursts: one check for them
    int m_reconnectDelay = 10;
    bool m_active = false;
    bool m_pushConnected = false;
    bool m_pushRefused = false;   // wrong login for notify_push: poll instead
    QPointer<QNetworkReply> m_reply;
    QByteArray m_etag;
    QDateTime m_lastCheck;
    QString m_error;
    bool m_serverDnd = false;
    QString m_callToken;
    QString m_callName;
    QDateTime m_callStart;
    bool m_callVideo = false;
    bool m_dndFromServer = false;
    bool m_lastDnd = false;
    QString m_shownToken;
    qint64 m_lastSeenId = 0;           // newest notification already announced
    QHash<QString, Notification *> m_shown;     // token -> notification
    QHash<QString, qint64> m_shownNewest;       // token -> newest id in it
    QHash<QString, qint64> m_dismissed;         // token -> newest id when the user removed it
    QHash<QString, QString> m_replied;          // token -> text just sent from a notification
    Ringer *m_ringer;
    QString m_ringingToken;
    qint64 m_ringingNotification = 0;
    Notification *m_callNotification = nullptr;
    QTimer m_ringTimeout;     // stops ringing after 45 s
    QTimer m_ringWatch;       // asks whether the call is still there
    QSet<QString> m_checkingCalls;
};

#endif
