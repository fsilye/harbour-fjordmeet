// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_SIGNALING_H
#define FJORDMEET_SIGNALING_H

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>

class QWebSocket;

// "Ola is typing …" for the open conversation (0.11), over Talk's
// signaling server (HPB) when the server has one. While active: reads
// v3/signaling/settings, connects to the signaling server's websocket,
// joins the conversation (POST v4/room/{token}/participants/active, never
// pushing out a call on another device) and its signaling room, and sends
// and receives startedTyping / stoppedTyping. Nothing without an HPB, or
// when the user hides typing on the server. Leaves when inactive.
// QML type FjordMeet 1.0 Signaling. Log category fjordmeet.signaling.
class Signaling : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY tokenChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    // The names of those typing now
    Q_PROPERTY(QStringList typing READ typing NOTIFY typingChanged)
    // "unknown" before asking, "internal" (no HPB), "external" (HPB)
    Q_PROPERTY(QString mode READ mode NOTIFY stateChanged)
    // In the signaling room: typing goes both ways
    Q_PROPERTY(bool joined READ joined NOTIFY stateChanged)

public:
    explicit Signaling(QObject *parent = nullptr);
    ~Signaling();

    QString token() const { return m_token; }
    void setToken(const QString &token);
    bool active() const { return m_active; }
    void setActive(bool active);
    QStringList typing() const;
    QString mode() const { return m_mode; }
    bool joined() const { return m_joined; }

    // The user typed (call on every change of the text) / stopped (sent, cleared)
    Q_INVOKABLE void typed();
    Q_INVOKABLE void stopped();

signals:
    void tokenChanged();
    void activeChanged();
    void typingChanged();
    void stateChanged();

private:
    void update();
    void start();
    void stop();
    void connectSocket();
    void received(const QString &text);
    void joinConversation();
    void send(const QJsonObject &message);
    void sendTyping(bool started, const QStringList &sessions);
    void retryLater();
    void setJoined(bool joined);
    QStringList others() const;

    struct Person { QString userId; QString name; };

    QString m_token;
    bool m_active = false;
    bool m_running = false;
    int m_generation = 0;
    QString m_mode = QStringLiteral("unknown");
    bool m_joined = false;
    QWebSocket *m_socket = nullptr;
    QString m_server;        // the signaling server, from the settings
    QString m_ticket;
    QString m_userId;
    QString m_sessionId;     // ours on the signaling server
    QString m_roomSession;   // ours in the conversation (Nextcloud)
    QString m_joinedToken;   // the conversation joined on Nextcloud
    QHash<QString, Person> m_sessions;   // in the room, by signaling session
    QHash<QString, qint64> m_typers;     // session -> when the last startedTyping came (ms)
    bool m_typing = false;
    QTimer m_stopTimer;      // stoppedTyping after a pause
    QTimer m_repeatTimer;    // startedTyping again while typing on
    QTimer m_expireTimer;    // forgets typers who said nothing more
    QTimer m_retryTimer;
    int m_failures = 0;
};

#endif
