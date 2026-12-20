// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "signaling.h"
#include "account.h"
#include "ocs.h"
#include "signalingformat.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QWebSocket>

Q_LOGGING_CATEGORY(lcSignaling, "fjordmeet.signaling", QtInfoMsg)

namespace {
const int StopAfterMs = 5000;     // no key for this long: stopped typing
const int RepeatMs = 10000;       // still typing: say so again
const int ExpireMs = 15000;       // a typer who said nothing for this long is gone
const int RetryMs[] = { 2000, 5000, 15000, 30000, 60000 };
}

Signaling::Signaling(QObject *parent)
    : QObject(parent)
{
    m_stopTimer.setSingleShot(true);
    m_stopTimer.setInterval(StopAfterMs);
    connect(&m_stopTimer, &QTimer::timeout, this, &Signaling::stopped);
    m_repeatTimer.setInterval(RepeatMs);
    connect(&m_repeatTimer, &QTimer::timeout, this, [this]() {
        if (m_typing)
            sendTyping(true, others());
    });
    m_expireTimer.setInterval(1000);
    connect(&m_expireTimer, &QTimer::timeout, this, [this]() {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        bool changed = false;
        for (auto it = m_typers.begin(); it != m_typers.end();) {
            if (now - it.value() > ExpireMs) {
                it = m_typers.erase(it);
                changed = true;
            } else {
                ++it;
            }
        }
        if (m_typers.isEmpty())
            m_expireTimer.stop();
        if (changed)
            emit typingChanged();
    });
    m_retryTimer.setSingleShot(true);
    connect(&m_retryTimer, &QTimer::timeout, this, &Signaling::start);
    if (Account *account = Account::current()) {
        connect(account, &Account::stateChanged, this, &Signaling::update);
        connect(account, &Account::accountChanged, this, &Signaling::update);
    }
}

Signaling::~Signaling()
{
    stop();
}

void Signaling::setToken(const QString &token)
{
    if (token == m_token)
        return;
    stop();
    m_token = token;
    emit tokenChanged();
    update();
}

void Signaling::setActive(bool active)
{
    if (active == m_active)
        return;
    m_active = active;
    emit activeChanged();
    update();
}

QStringList Signaling::typing() const
{
    QStringList names;
    for (auto it = m_typers.constBegin(); it != m_typers.constEnd(); ++it) {
        const Person person = m_sessions.value(it.key());
        if (!person.name.isEmpty() && !names.contains(person.name))
            names << person.name;
    }
    names.sort(Qt::CaseInsensitive);
    return names;
}

void Signaling::update()
{
    Account *account = Account::current();
    const bool wanted = m_active && !m_token.isEmpty() && account && account->loggedIn()
            && account->typingShared();
    if (wanted && !m_running) {
        m_failures = 0;
        start();
    } else if (!wanted && m_running) {
        stop();
    }
}

void Signaling::start()
{
    m_running = true;
    const int generation = ++m_generation;
    QVariantMap params;
    params.insert(QStringLiteral("token"), m_token);
    Ocs::send(this, "GET", Ocs::spreed(QStringLiteral("v3/signaling/settings")), params,
              [this, generation](int status, const QJsonValue &data, const QString &detail) {
        if (generation != m_generation || !m_running)
            return;
        if (!Ocs::ok(status)) {
            qCInfo(lcSignaling) << "settings failed" << detail;
            retryLater();
            return;
        }
        const QJsonObject settings = data.toObject();
        m_server = settings.value(QStringLiteral("server")).toString();
        const QJsonObject v1 = settings.value(QStringLiteral("helloAuthParams")).toObject()
                .value(QStringLiteral("1.0")).toObject();
        m_ticket = v1.value(QStringLiteral("ticket")).toString(settings.value(QStringLiteral("ticket")).toString());
        m_userId = v1.value(QStringLiteral("userid")).toString(settings.value(QStringLiteral("userId")).toString());
        const QString mode = m_server.isEmpty() ? QStringLiteral("internal") : QStringLiteral("external");
        if (mode != m_mode) {
            m_mode = mode;
            emit stateChanged();
        }
        if (m_server.isEmpty()) {
            qCInfo(lcSignaling) << "no signaling server: no typing";
            return;
        }
        connectSocket();
    });
}

void Signaling::connectSocket()
{
    const QUrl url = SignalingFormat::websocketUrl(m_server);
    if (!url.isValid()) {
        qCInfo(lcSignaling) << "unusable signaling server address" << m_server;
        return;
    }
    if (m_socket)
        m_socket->deleteLater();
    m_socket = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    QWebSocket *socket = m_socket;
    connect(socket, &QWebSocket::connected, this, [this, socket]() {
        if (socket != m_socket)
            return;
        Account *account = Account::current();
        if (!account)
            return;
        qCInfo(lcSignaling) << "connected";
        send(SignalingFormat::hello(account->server() + Ocs::spreed(QStringLiteral("v3/signaling/backend")),
                                    m_userId, m_ticket));
    });
    connect(socket, &QWebSocket::textMessageReceived, this, [this, socket](const QString &text) {
        if (socket == m_socket)
            received(text);
    });
    connect(socket, &QWebSocket::disconnected, this, [this, socket]() {
        if (socket != m_socket)
            return;
        qCInfo(lcSignaling) << "disconnected" << socket->closeCode() << socket->closeReason();
        m_socket = nullptr;
        socket->deleteLater();
        setJoined(false);
        if (m_running)
            retryLater();
    });
    socket->open(url);
}

void Signaling::received(const QString &text)
{
    const SignalingFormat::Incoming in = SignalingFormat::read(QJsonDocument::fromJson(text.toUtf8()).object());
    if (in.kind == QStringLiteral("hello")) {
        m_sessionId = in.sessionId;
        joinConversation();
    } else if (in.kind == QStringLiteral("room")) {
        m_failures = 0;
        setJoined(true);
    } else if (in.kind == QStringLiteral("error")) {
        qCInfo(lcSignaling) << "error" << in.errorCode << in.errorMessage;
        if (m_socket)
            m_socket->close();
    } else if (in.kind == QStringLiteral("event")) {
        QStringList newcomers;
        for (const SignalingFormat::Incoming::Person &p : in.joined) {
            m_sessions.insert(p.sessionId, Person{ p.userId, p.name });
            if (p.sessionId != m_sessionId)
                newcomers << p.sessionId;
        }
        bool changed = false;
        for (const QString &session : in.left) {
            m_sessions.remove(session);
            changed |= m_typers.remove(session) > 0;
        }
        if (changed)
            emit typingChanged();
        // Someone came while the user types: tell them too
        if (m_typing && !newcomers.isEmpty())
            sendTyping(true, newcomers);
    } else if (in.isTyping && !in.typingFrom.isEmpty() && in.typingFrom != m_sessionId) {
        // The user's own other devices do not count
        const Person person = m_sessions.value(in.typingFrom);
        if (!person.userId.isEmpty() && person.userId == m_userId)
            return;
        if (in.typingStarted) {
            const bool fresh = !m_typers.contains(in.typingFrom);
            m_typers.insert(in.typingFrom, QDateTime::currentMSecsSinceEpoch());
            if (!m_expireTimer.isActive())
                m_expireTimer.start();
            if (fresh)
                emit typingChanged();
        } else if (m_typers.remove(in.typingFrom) > 0) {
            emit typingChanged();
        }
    }
}

// Into the conversation on Nextcloud, then into its signaling room
void Signaling::joinConversation()
{
    const int generation = m_generation;
    QVariantMap params;
    // A call of the user's on another device is not pushed out: 409 instead
    params.insert(QStringLiteral("force"), false);
    Ocs::send(this, "POST", Ocs::spreed(QStringLiteral("v4/room/%1/participants/active").arg(Ocs::part(m_token))), params,
              [this, generation](int status, const QJsonValue &data, const QString &detail) {
        if (generation != m_generation || !m_running || !m_socket)
            return;
        if (!Ocs::ok(status)) {
            // 409: the user is in a call on another device; no typing then
            qCInfo(lcSignaling) << "joining the conversation failed" << detail;
            return;
        }
        m_roomSession = data.toObject().value(QStringLiteral("sessionId")).toString();
        m_joinedToken = m_token;
        send(SignalingFormat::room(m_token, m_roomSession));
    });
}

void Signaling::stop()
{
    ++m_generation;
    m_running = false;
    m_retryTimer.stop();
    if (m_typing)
        stopped();
    m_stopTimer.stop();
    m_repeatTimer.stop();
    if (m_socket) {
        QWebSocket *socket = m_socket;
        m_socket = nullptr;
        if (socket->state() == QAbstractSocket::ConnectedState) {
            const QByteArray bye = QJsonDocument(SignalingFormat::bye()).toJson(QJsonDocument::Compact);
            socket->sendTextMessage(QString::fromUtf8(bye));
        }
        socket->close();
        socket->deleteLater();
    }
    if (!m_joinedToken.isEmpty()) {
        // Out of the conversation on Nextcloud too; the answer does not matter
        Ocs::send(this, "DELETE", Ocs::spreed(QStringLiteral("v4/room/%1/participants/active").arg(Ocs::part(m_joinedToken))),
                  QVariantMap(), [](int, const QJsonValue &, const QString &) {});
        m_joinedToken.clear();
    }
    m_sessions.clear();
    m_sessionId.clear();
    m_roomSession.clear();
    if (!m_typers.isEmpty()) {
        m_typers.clear();
        emit typingChanged();
    }
    m_expireTimer.stop();
    setJoined(false);
}

void Signaling::retryLater()
{
    const int delay = RetryMs[qMin(m_failures++, int(sizeof(RetryMs) / sizeof(RetryMs[0])) - 1)];
    qCInfo(lcSignaling) << "again in" << delay / 1000 << "s";
    m_retryTimer.start(delay);
}

void Signaling::setJoined(bool joined)
{
    if (joined == m_joined)
        return;
    m_joined = joined;
    emit stateChanged();
}

void Signaling::send(const QJsonObject &message)
{
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState)
        m_socket->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

QStringList Signaling::others() const
{
    QStringList sessions;
    for (auto it = m_sessions.constBegin(); it != m_sessions.constEnd(); ++it) {
        if (it.key() != m_sessionId)
            sessions << it.key();
    }
    return sessions;
}

void Signaling::sendTyping(bool started, const QStringList &sessions)
{
    if (!m_joined)
        return;
    for (const QString &session : sessions)
        send(SignalingFormat::typing(started, session));
}

void Signaling::typed()
{
    if (!m_joined)
        return;
    m_stopTimer.start();
    if (m_typing)
        return;
    m_typing = true;
    m_repeatTimer.start();
    sendTyping(true, others());
}

void Signaling::stopped()
{
    m_stopTimer.stop();
    m_repeatTimer.stop();
    if (!m_typing)
        return;
    m_typing = false;
    sendTyping(false, others());
}
