// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "notifier.h"
#include "account.h"
#include "ocs.h"
#include "ringer.h"
#include "settings.h"
#include "store.h"

#include <QBuffer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QSet>
#include <QSettings>
#include <QUrl>
#include <QWebSocket>

#include <keepalive/backgroundactivity.h>
#include <nemonotifications-qt5/notification.h>

Q_LOGGING_CATEGORY(lcNotify, "fjordmeet.notify", QtInfoMsg)

namespace {

// The app's D-Bus service (appservice.cpp), which a notification calls
const QString Service = QStringLiteral("io.github.fsilye.harbour-fjordmeet");
const QString Path = QStringLiteral("/");
const QString Interface = QStringLiteral("io.github.fsilye.fjordmeet");

const QString LastSeenKey = QStringLiteral("notifier/lastSeenId");
// With push the server says when there is something; the heartbeat only
// checks that the websocket is still there
const int PushMinutes = 30;
const int RingSeconds = 45;          // as long as Talk keeps calling
const int CallWatchMs = 4000;
const qint64 FreshCallSeconds = 120; // an older call notification does not ring

BackgroundActivity::Frequency frequency(int minutes)
{
    if (minutes <= 2)
        return BackgroundActivity::TwoAndHalfMinutes;
    if (minutes <= 5)
        return BackgroundActivity::FiveMinutes;
    if (minutes <= 10)
        return BackgroundActivity::TenMinutes;
    if (minutes <= 15)
        return BackgroundActivity::FifteenMinutes;
    if (minutes <= 30)
        return BackgroundActivity::ThirtyMinutes;
    return BackgroundActivity::OneHour;
}

int statusOf(QNetworkReply *reply)
{
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

QString str(const QJsonObject &o, const char *key)
{
    return o.value(QLatin1String(key)).toString();
}

} // namespace

QString Notifier::tokenOf(const QString &objectId)
{
    return objectId.section(QLatin1Char('/'), 0, 0);
}

Notifier::Notifier(Account *account, Settings *settings, QObject *parent)
    : QObject(parent)
    , m_account(account)
    , m_settings(settings)
    , m_activity(new BackgroundActivity(this))
    , m_ringer(new Ringer(this))
{
    m_ringTimeout.setSingleShot(true);
    m_ringTimeout.setInterval(RingSeconds * 1000);
    connect(&m_ringTimeout, &QTimer::timeout, this, [this]() {
        qCInfo(lcNotify) << "nobody answered" << m_ringingToken;
        stopRinging();
        check();   // the missed call shows as a notification
    });
    m_ringWatch.setInterval(CallWatchMs);
    connect(&m_ringWatch, &QTimer::timeout, this, &Notifier::watchCall);
    m_lastSeenId = QSettings().value(LastSeenKey).toLongLong();
    m_lastDnd = settings->doNotDisturb();

    // Notifications left from an earlier run are made again by the first check
    for (QObject *old : Notification::notifications()) {
        if (Notification *n = qobject_cast<Notification *>(old))
            n->close();
        delete old;
    }

    connect(m_activity, &BackgroundActivity::running, this, &Notifier::check);
    m_reconnect.setSingleShot(true);
    connect(&m_reconnect, &QTimer::timeout, this, &Notifier::connectPush);
    m_soon.setSingleShot(true);
    m_soon.setInterval(1500);
    connect(&m_soon, &QTimer::timeout, this, &Notifier::check);

    connect(account, &Account::stateChanged, this, &Notifier::update);
    connect(account, &Account::accountChanged, this, &Notifier::update);
    connect(settings, &Settings::changed, this, [this]() {
        if (m_settings->doNotDisturb() != m_lastDnd) {
            m_lastDnd = m_settings->doNotDisturb();
            if (!m_dndFromServer)
                sendStatus();
            emit statusChanged();
        }
        update();
    });
    // Back in front: what was read meanwhile goes away
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive && m_active)
            check();
    });
    update();
}

Notifier::~Notifier()
{
    disconnectPush();
}

bool Notifier::quiet() const
{
    return m_settings->doNotDisturb() || m_serverDnd;
}

void Notifier::setShownToken(const QString &token)
{
    if (token == m_shownToken)
        return;
    m_shownToken = token;
    if (!token.isEmpty())
        withdraw(token);
    emit shownTokenChanged();
}

// Starts or stops following the server
void Notifier::update()
{
    const bool active = m_settings->notifications() && m_account->loggedIn()
            && m_account->hasNotifications();
    if (active == m_active) {
        if (active && !m_socket && m_account->hasPush() && !m_pushRefused)
            connectPush();
        return;
    }
    m_active = active;
    qCInfo(lcNotify) << (active ? "on" : "off") << "push:" << m_account->hasPush();
    if (active) {
        m_etag.clear();
        if (m_account->hasPush())
            connectPush();
        check();
    } else {
        disconnectPush();
        m_activity->stop();
        if (m_reply)
            m_reply->abort();
        for (const QString &token : m_shown.keys())
            withdraw(token);
    }
    emit statusChanged();
}

void Notifier::scheduleNext()
{
    if (!m_active) {
        m_activity->stop();
        return;
    }
    // Also a chance to get the websocket back
    if (m_account->hasPush() && !m_socket && !m_pushRefused)
        connectPush();
    m_activity->wait(frequency(m_pushConnected ? PushMinutes : m_settings->checkMinutes()));
}

void Notifier::check()
{
    if (!m_active) {
        m_activity->stop();
        return;
    }
    if (m_reply)
        return;
    // Keeps the phone awake until the answer is in
    if (m_activity->state() != BackgroundActivity::Running)
        m_activity->run();
    QNetworkRequest request = m_account->apiRequest(
                QStringLiteral("/ocs/v2.php/apps/notifications/api/v2/notifications?format=json"));
    if (!m_etag.isEmpty())
        request.setRawHeader("If-None-Match", m_etag);
    QNetworkReply *reply = m_account->network()->get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const int status = statusOf(reply);
        m_lastCheck = QDateTime::currentDateTime();
        // The user's status on the server: do not disturb there too
        const QByteArray userStatus = reply->rawHeader("X-Nextcloud-User-Status");
        if (!userStatus.isEmpty())
            serverStatusIs(QString::fromUtf8(userStatus));
        if (status == 304) {
            setError(QString());
        } else if (status == 200) {
            m_etag = reply->rawHeader("ETag");
            const QJsonArray data = QJsonDocument::fromJson(reply->readAll()).object()
                    .value(QStringLiteral("ocs")).toObject().value(QStringLiteral("data")).toArray();
            QHash<QString, Group> groups;
            qint64 newest = 0;
            for (const QJsonValue &value : data) {
                const QJsonObject n = value.toObject();
                if (str(n, "app") != QStringLiteral("spreed"))
                    continue;
                const qint64 id = n.value(QStringLiteral("notification_id")).toVariant().toLongLong();
                const QString token = tokenOf(str(n, "object_id"));
                if (token.isEmpty())
                    continue;
                newest = qMax(newest, id);
                Group &group = groups[token];
                group.token = token;
                ++group.count;
                if (id < group.newestId)
                    continue;
                group.newestId = id;
                group.time = QDateTime::fromString(str(n, "datetime"), Qt::ISODate);
                group.call = str(n, "object_type") == QStringLiteral("call");
                if (group.call)
                    group.callId = id;
                const QString subject = str(n, "subject");
                const QString message = str(n, "message");
                // Who wrote, for group conversations: Talk names them in the subject
                const QJsonObject params = n.value(QStringLiteral("subjectRichParameters")).toObject();
                const QString actor = params.value(QStringLiteral("user")).toObject()
                        .value(QStringLiteral("name")).toString();
                const QString room = params.value(QStringLiteral("call")).toObject()
                        .value(QStringLiteral("name")).toString();
                if (group.call)
                    group.caller = actor;
                group.summary = conversationName(token);
                if (group.summary.isEmpty())
                    group.summary = room.isEmpty() ? subject : room;
                if (message.isEmpty())
                    group.body = subject;
                else if (!actor.isEmpty() && actor != group.summary)
                    group.body = actor + QStringLiteral(": ") + message;
                else
                    group.body = message;
            }
            setError(QString());
            processed(groups.values(), newest);
        } else {
            setError(status == 0 ? reply->errorString() : QString::number(status));
            qCInfo(lcNotify) << "check failed" << m_error;
        }
        emit statusChanged();
        scheduleNext();
    });
}

void Notifier::processed(const QList<Group> &groups, qint64 newestId)
{
    QSet<QString> tokens;
    const bool inFront = qApp->applicationState() == Qt::ApplicationActive;
    for (const Group &group : groups) {
        tokens.insert(group.token);
        // Ringing, or finding out whether to: the call notification stands for it
        if (group.token == m_ringingToken || m_checkingCalls.contains(group.token))
            continue;
        // A new call: rings if the call is still there (also on screen)
        const bool fresh = !group.time.isValid()
                || group.time.secsTo(QDateTime::currentDateTime()) < FreshCallSeconds;
        if (group.call && group.callId == group.newestId && group.newestId > m_lastSeenId && fresh
                && !quiet()) {
            checkCall(group, true);
            continue;
        }
        // Read on screen: the server takes it away when the chat marks it read
        if (inFront && group.token == m_shownToken)
            continue;
        if (group.newestId <= m_dismissed.value(group.token, 0))
            continue;
        if (m_shown.contains(group.token) && m_shownNewest.value(group.token) == group.newestId)
            continue;
        show(group, group.newestId > m_lastSeenId && !quiet());
    }
    for (const QString &token : m_shown.keys()) {
        if (!tokens.contains(token))
            withdraw(token);
    }
    for (auto it = m_dismissed.begin(); it != m_dismissed.end();) {
        if (!tokens.contains(it.key()))
            it = m_dismissed.erase(it);
        else
            ++it;
    }
    if (newestId > m_lastSeenId) {
        m_lastSeenId = newestId;
        QSettings().setValue(LastSeenKey, m_lastSeenId);
    }
    qCInfo(lcNotify) << groups.size() << "conversations with notifications," << m_shown.size() << "shown";
}

void Notifier::show(const Group &group, bool loud)
{
    Notification *n = m_shown.value(group.token);
    if (!n) {
        n = new Notification(this);
        n->setAppName(QStringLiteral("FjordMeet"));
        n->setAppIcon(QStringLiteral("/usr/share/icons/hicolor/172x172/apps/harbour-fjordmeet.png"));
        const QString token = group.token;
        connect(n, &Notification::closed, this, [this, token, n](uint reason) {
            if (m_shown.value(token) != n)
                return;
            m_shown.remove(token);
            if (reason == Notification::DismissedByUser)
                m_dismissed.insert(token, m_shownNewest.value(token));
            m_shownNewest.remove(token);
            n->deleteLater();
        });
        connect(n, &Notification::inputActionInvoked, this, [this, token](const QString &, const QString &text) {
            action(token, QStringLiteral("reply"), text);
        });
        m_shown.insert(group.token, n);
    }
    m_shownNewest.insert(group.token, group.newestId);
    // The sound and light of a chat message
    n->setCategory(QStringLiteral("x-nemo.messaging.im"));
    n->setSummary(group.summary);
    n->setBody(group.body);
    n->setPreviewSummary(loud ? group.summary : QString());
    n->setPreviewBody(loud ? group.body : QString());
    n->setItemCount(group.count);
    if (group.time.isValid())
        n->setTimestamp(group.time);
    QVariant open = Notification::remoteAction(QStringLiteral("default"), QString(),
            Service, Path, Interface, QStringLiteral("openConversation"),
            QVariantList() << group.token << QStringLiteral("open"));
    //: Notification button: answer the message (in the notification where the phone allows it)
    QString label = tr("Reply");
    QVariant reply = Notification::remoteAction(QStringLiteral("reply"), label,
            Service, Path, Interface, QStringLiteral("openConversation"),
            QVariantList() << group.token << QStringLiteral("reply"));
    // Gives back the action with the text field; it does not change "reply"
    // itself (before 0.12.2 the result was dropped, so there was no field)
    reply = Notification::actionSetInputFormat(reply, label, true);
    n->setRemoteActions(QVariantList() << open << reply);
    n->publish();
    qCInfo(lcNotify) << "shown" << group.token << group.count << (loud ? "loud" : "quiet");
}

// Rings only if the conversation has a call now that the user is not in
void Notifier::checkCall(const Group &group, bool loud)
{
    m_checkingCalls.insert(group.token);
    Ocs::send(this, "GET", Ocs::spreed(QStringLiteral("v4/room/") + Ocs::part(group.token)), QVariantMap(),
              [this, group, loud](int status, const QJsonValue &data, const QString &detail) {
        m_checkingCalls.remove(group.token);
        const QJsonObject room = data.toObject();
        const bool hasCall = room.value(QStringLiteral("hasCall")).toBool();
        const bool inCall = room.value(QStringLiteral("participantFlags")).toInt() > 0;
        qCInfo(lcNotify) << "call in" << group.token << ":" << status << detail
                         << "hasCall" << hasCall << "in it" << inCall;
        if (Ocs::ok(status) && hasCall && !inCall && m_ringingToken.isEmpty() && group.token != m_callToken)
            startRinging(group);
        else if (group.token != m_ringingToken)
            show(group, loud && !(Ocs::ok(status) && inCall));
    });
}

void Notifier::startRinging(const Group &group)
{
    withdraw(group.token);
    m_ringingToken = group.token;
    m_ringingNotification = group.callId;
    m_ringer->start();
    Notification *n = new Notification(this);
    m_callNotification = n;
    n->setAppName(QStringLiteral("FjordMeet"));
    n->setAppIcon(QStringLiteral("/usr/share/icons/hicolor/172x172/apps/harbour-fjordmeet.png"));
    n->setUrgency(Notification::Critical);
    n->setHintValue(QStringLiteral("x-nemo-display-on"), true);
    n->setHintValue(QStringLiteral("x-nemo-priority"), 120);
    const QString who = !group.caller.isEmpty() ? group.caller : group.summary;
    //: Notification of an incoming call. %1 is who calls
    const QString title = tr("%1 is calling").arg(who);
    QString body = group.caller.isEmpty() || group.caller == group.summary
            //: Notification of an incoming call: a call with one person
            ? tr("Call in FjordMeet")
            //: Notification of an incoming call in a group; %1 is the conversation
            : tr("Call in %1").arg(group.summary);
    n->setSummary(title);
    n->setBody(body);
    n->setPreviewSummary(title);
    n->setPreviewBody(body);
    if (group.time.isValid())
        n->setTimestamp(group.time);
    const QVariant open = Notification::remoteAction(QStringLiteral("default"), QString(),
            Service, Path, Interface, QStringLiteral("openConversation"),
            QVariantList() << group.token << QStringLiteral("answer"));
    //: Notification button for an incoming call
    const QVariant answer = Notification::remoteAction(QStringLiteral("answer"), tr("Answer"),
            Service, Path, Interface, QStringLiteral("openConversation"),
            QVariantList() << group.token << QStringLiteral("answer"));
    //: Notification button for an incoming call
    const QVariant decline = Notification::remoteAction(QStringLiteral("decline"), tr("Decline"),
            Service, Path, Interface, QStringLiteral("openConversation"),
            QVariantList() << group.token << QStringLiteral("decline"));
    n->setRemoteActions(QVariantList() << open << answer << decline);
    connect(n, &Notification::closed, this, [this, n](uint reason) {
        if (m_callNotification != n)
            return;
        m_callNotification = nullptr;
        n->deleteLater();
        // Swiped away: quiet, as Decline but without telling the server
        if (reason == Notification::DismissedByUser)
            stopRinging();
    });
    n->publish();
    m_ringTimeout.start();
    m_ringWatch.start();
    qCInfo(lcNotify) << "ringing" << group.token << who;
    emit ringingChanged();
}

// Answered on another device, or the caller gave up: stop
void Notifier::watchCall()
{
    if (m_ringingToken.isEmpty()) {
        m_ringWatch.stop();
        return;
    }
    const QString token = m_ringingToken;
    Ocs::send(this, "GET", Ocs::spreed(QStringLiteral("v4/room/") + Ocs::part(token)), QVariantMap(),
              [this, token](int status, const QJsonValue &data, const QString &) {
        if (token != m_ringingToken || !Ocs::ok(status))
            return;
        const QJsonObject room = data.toObject();
        if (!room.value(QStringLiteral("hasCall")).toBool()
                || room.value(QStringLiteral("participantFlags")).toInt() > 0) {
            qCInfo(lcNotify) << "call over or answered elsewhere" << token;
            stopRinging();
            check();
        }
    });
}

void Notifier::stopRinging()
{
    if (m_ringingToken.isEmpty())
        return;
    m_ringer->stop();
    m_ringTimeout.stop();
    m_ringWatch.stop();
    if (Notification *n = m_callNotification) {
        m_callNotification = nullptr;
        n->close();
        n->deleteLater();
    }
    m_ringingToken.clear();
    emit ringingChanged();
}

void Notifier::withdraw(const QString &token)
{
    Notification *n = m_shown.take(token);
    m_shownNewest.remove(token);
    if (n) {
        n->close();
        n->deleteLater();
    }
}

void Notifier::action(const QString &token, const QString &mode, const QString &text)
{
    qCInfo(lcNotify) << "action" << token << mode << (text.isEmpty() ? "" : "with text");
    if (mode == QStringLiteral("answer")) {
        if (token == m_ringingToken)
            stopRinging();
        withdraw(token);
        emit callRequested(token);
        return;
    }
    if (mode == QStringLiteral("decline")) {
        const qint64 id = token == m_ringingToken ? m_ringingNotification : 0;
        if (token == m_ringingToken)
            stopRinging();
        withdraw(token);
        if (id > 0 && m_account->loggedIn()) {
            // Gone on the server too, so it does not come back
            Ocs::send(this, "DELETE", QStringLiteral("/ocs/v2.php/apps/notifications/api/v2/notifications/%1").arg(id),
                      QVariantMap(), [](int, const QJsonValue &, const QString &) {});
        }
        return;
    }
    if (mode == QStringLiteral("reply") && !text.trimmed().isEmpty()) {
        // The phone may report it twice: by D-Bus and to the notification
        if (m_replied.value(token) == text)
            return;
        m_replied.insert(token, text);
        QTimer::singleShot(10000, this, [this, token]() { m_replied.remove(token); });
        emit replyRequested(token, text);
        markRead(token);
        withdraw(token);
        return;
    }
    if (mode == QStringLiteral("reply")) {
        // "Reply" without text: open the chat, unless the text comes right after
        QTimer::singleShot(800, this, [this, token]() {
            if (m_replied.contains(token))
                return;
            withdraw(token);
            emit openRequested(token, true);
        });
        return;
    }
    withdraw(token);
    emit openRequested(token, false);
}

// Answered in the notification: read up to now (Talk's chat-read-last)
void Notifier::markRead(const QString &token)
{
    if (!m_account->loggedIn())
        return;
    QNetworkReply *reply = m_account->network()->post(m_account->apiRequest(
            QStringLiteral("/ocs/v2.php/apps/spreed/api/v1/chat/") + token + QStringLiteral("/read")),
            QByteArray());
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
}

void Notifier::callStarted(const QString &token, const QString &name, bool video)
{
    if (token == m_ringingToken)
        stopRinging();
    m_callToken = token;
    m_callName = name;
    m_callVideo = video;
    m_callStart = QDateTime::currentDateTime();
    qCInfo(lcNotify) << "in call" << token << (video ? "video" : "audio");
    emit callChanged();
}

void Notifier::callEnded(const QString &token)
{
    if (token != m_callToken)
        return;
    m_callToken.clear();
    m_callName.clear();
    m_callStart = QDateTime();
    qCInfo(lcNotify) << "call left" << token;
    emit callChanged();
}

void Notifier::serverStatusIs(const QString &status)
{
    const bool dnd = status == QLatin1String("dnd");
    if (dnd != m_serverDnd) {
        m_serverDnd = dnd;
        m_dndFromServer = true;
        m_settings->setDoNotDisturb(dnd);
        m_dndFromServer = false;
    }
    emit userStatusSeen(status);
}

// Do not disturb changed in the app: the same status on the server
void Notifier::sendStatus()
{
    if (!m_account->loggedIn() || !m_account->hasUserStatus())
        return;
    QNetworkRequest request = m_account->apiRequest(
                QStringLiteral("/ocs/v2.php/apps/user_status/api/v1/user_status/status"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    const QByteArray body = "statusType=" + QByteArray(m_settings->doNotDisturb() ? "dnd" : "online");
    QNetworkReply *reply = m_account->network()->put(request, body);
    m_serverDnd = m_settings->doNotDisturb();
    const QString sent = m_serverDnd ? QStringLiteral("dnd") : QStringLiteral("online");
    connect(reply, &QNetworkReply::finished, this, [this, reply, sent]() {
        const int status = statusOf(reply);
        qCInfo(lcNotify) << "status sent:" << status;
        reply->deleteLater();
        if (status >= 200 && status < 300)
            emit userStatusSeen(sent);
    });
}

void Notifier::connectPush()
{
    if (!m_active || m_socket || !m_account->hasPush() || m_pushRefused)
        return;
    m_socket = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    QWebSocket *socket = m_socket;
    connect(socket, &QWebSocket::connected, this, [this, socket]() {
        // notify_push takes the login as the first two messages
        socket->sendTextMessage(m_account->loginName());
        socket->sendTextMessage(m_account->appPassword());
    });
    connect(socket, &QWebSocket::textMessageReceived, this, &Notifier::pushMessage);
    connect(socket, &QWebSocket::disconnected, this, [this, socket]() {
        if (socket != m_socket)
            return;
        m_socket = nullptr;
        socket->deleteLater();
        const bool was = m_pushConnected;
        m_pushConnected = false;
        if (was)
            emit statusChanged();
        if (m_active && !m_pushRefused) {
            qCInfo(lcNotify) << "push closed; again in" << m_reconnectDelay << "s";
            m_reconnect.start(m_reconnectDelay * 1000);
            m_reconnectDelay = qMin(m_reconnectDelay * 3, 15 * 60);
            // Until then: ask as without push
            scheduleNext();
        }
    });
    qCInfo(lcNotify) << "push: connecting";
    socket->open(QUrl(m_account->pushWebsocket()));
}

void Notifier::disconnectPush()
{
    m_reconnect.stop();
    if (QWebSocket *socket = m_socket) {
        m_socket = nullptr;
        socket->disconnect(this);
        socket->close();
        socket->deleteLater();
    }
    if (m_pushConnected) {
        m_pushConnected = false;
        emit statusChanged();
    }
}

void Notifier::pushMessage(const QString &message)
{
    if (message == QStringLiteral("authenticated")) {
        qCInfo(lcNotify) << "push: connected";
        m_pushConnected = true;
        m_reconnectDelay = 10;
        emit statusChanged();
        // Missed while it was away
        check();
    } else if (message.startsWith(QStringLiteral("notify_notification"))) {
        m_soon.start();
    } else if (message.startsWith(QStringLiteral("err:"))) {
        qCInfo(lcNotify) << "push refused:" << message;
        m_pushRefused = true;
        disconnectPush();
        scheduleNext();
    }
}

void Notifier::setError(const QString &error)
{
    m_error = error;
}

QString Notifier::conversationName(const QString &token) const
{
    for (const Store::Conversation &c : Store::instance().conversations()) {
        if (c.token == token)
            return c.displayName;
    }
    return QString();
}
