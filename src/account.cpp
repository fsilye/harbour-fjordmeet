// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "account.h"
#include "secretstore.h"
#include "authnetwork.h"
#include "loginlink.h"

#include <QGuiApplication>
#include <QJsonArray>
#include <QLoggingCategory>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>
#include <QUrlQuery>

namespace {
const int PollInterval = 2000;             // ms between questions to the server
const qint64 LoginTimeout = 20 * 60 * 1000; // the server keeps a login open for 20 minutes

const QString KeyServer = QStringLiteral("account/server");
const QString KeyLastServer = QStringLiteral("account/lastServer");
const QString KeyLoginName = QStringLiteral("account/loginName");
const QString KeyUserId = QStringLiteral("account/userId");
const QString KeyDisplayName = QStringLiteral("account/displayName");
const QString KeyServerVersion = QStringLiteral("account/serverVersion");
const QString KeyTalkVersion = QStringLiteral("account/talkVersion");
const QString KeyTalkFeatures = QStringLiteral("account/talkFeatures");
const QString KeyCallsEnabled = QStringLiteral("account/callsEnabled");
const QString KeyCanCreate = QStringLiteral("account/canCreateConversations");
const QString KeyAttachments = QStringLiteral("account/attachmentsAllowed");
const QString KeyMaxLength = QStringLiteral("account/maxMessageLength");
const QString KeyTypingPrivacy = QStringLiteral("account/typingPrivacy");
const QString KeyAttachmentsFolder = QStringLiteral("account/attachmentsFolder");
const QString KeyNotifications = QStringLiteral("account/notifications");
const QString KeyUserStatus = QStringLiteral("account/userStatus");
const QString KeyPushWebsocket = QStringLiteral("account/pushWebsocket");

// The conversation API FjordMeet is written against (Talk 12 and newer)
const QString RequiredFeature = QStringLiteral("conversation-v4");

QString userAgent()
{
    // The server shows this as the name of the app password under
    // Settings > Security, so the user knows what to revoke.
    return QStringLiteral("FjordMeet (Sailfish OS)");
}

// "cloud.example.org" -> "https://cloud.example.org"; keeps http:// if typed.
// Returns an empty string when the address cannot be a server.
QString normalize(const QString &address)
{
    QString text = address.trimmed();
    if (text.isEmpty())
        return QString();
    if (!text.contains(QStringLiteral("://")))
        text.prepend(QStringLiteral("https://"));
    QUrl url(text, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty()
            || (url.scheme() != QStringLiteral("https") && url.scheme() != QStringLiteral("http")))
        return QString();
    url.setQuery(QString());
    url.setFragment(QString());
    QString path = url.path();
    // A pasted link to the web interface: keep only the server's base path
    const int index = path.indexOf(QStringLiteral("/index.php"));
    if (index >= 0)
        path = path.left(index);
    while (path.endsWith(QLatin1Char('/')))
        path.chop(1);
    url.setPath(path);
    return url.toString();
}
}

Account *Account::s_current = nullptr;

Account::Account(QObject *parent)
    : QObject(parent)
    , m_net(new QNetworkAccessManager(this))
    , m_secrets(new SecretStore(this))
{
    m_pollTimer.setSingleShot(true);
    m_pollTimer.setInterval(PollInterval);
    connect(&m_pollTimer, &QTimer::timeout, this, &Account::poll);
    m_restoreTimer.setSingleShot(true);
    connect(&m_restoreTimer, &QTimer::timeout, this, &Account::loadPassword);
    // Unlocked and opened: the keyring may be open now
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive && waitingForPassword() && m_restoreTimer.isActive()) {
            m_restoreTimer.stop();
            loadPassword();
        }
    });
    s_current = this;
    restore();
}

Account::~Account()
{
    if (s_current == this)
        s_current = nullptr;
}

bool Account::busy() const
{
    return m_state == Restoring || m_state == Starting || m_state == Waiting
            || m_state == Checking || m_state == LoggingOut;
}

void Account::setState(State state)
{
    if (m_state != state) {
        m_state = state;
        emit stateChanged();
    }
}

void Account::fail(Error error, const QString &detail)
{
    m_error = error;
    m_errorDetail = detail;
    emit errorChanged();
}

void Account::clearError()
{
    if (m_error != NoError) {
        m_error = NoError;
        m_errorDetail.clear();
        emit errorChanged();
    }
}

QNetworkRequest Account::request(const QString &url) const
{
    QNetworkRequest req{QUrl(url)};
    req.setHeader(QNetworkRequest::UserAgentHeader, userAgent());
    req.setRawHeader("Accept", "application/json");
    return req;
}

QNetworkRequest Account::authRequest(const QString &server, const QString &path,
                                     const QString &loginName, const QString &password) const
{
    QNetworkRequest req = request(server + path);
    req.setRawHeader("OCS-APIRequest", "true");
    req.setRawHeader("Authorization", "Basic "
                     + (loginName + QLatin1Char(':') + password).toUtf8().toBase64());
    req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    return req;
}

// Calls handler(status, json) for a reply of the current login attempt.
// status is the HTTP status, or 0 for a network error (reported here).
void Account::finished(QNetworkReply *reply, std::function<void(int, const QJsonObject &)> handler)
{
    const int generation = m_generation;
    connect(reply, &QNetworkReply::finished, this, [this, reply, handler, generation]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;   // cancelled meanwhile
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 0) {
            fail(NetworkError, reply->errorString());
            handler(0, QJsonObject());
            return;
        }
        const QJsonObject json = QJsonDocument::fromJson(reply->readAll()).object();
        handler(status, json);
    });
}

void Account::restore()
{
    QSettings settings;
    m_lastServer = settings.value(KeyLastServer).toString();
    m_server = settings.value(KeyServer).toString();
    m_loginName = settings.value(KeyLoginName).toString();
    m_userId = settings.value(KeyUserId).toString();
    m_displayName = settings.value(KeyDisplayName).toString();
    m_serverVersion = settings.value(KeyServerVersion).toString();
    m_talkVersion = settings.value(KeyTalkVersion).toString();
    m_talkFeatures = settings.value(KeyTalkFeatures).toStringList();
    m_callsEnabled = settings.value(KeyCallsEnabled).toBool();
    m_canCreateConversations = settings.value(KeyCanCreate).toBool();
    m_attachmentsAllowed = settings.value(KeyAttachments).toBool();
    m_maxMessageLength = settings.value(KeyMaxLength).toInt();
    m_typingPrivacy = settings.value(KeyTypingPrivacy).toInt();
    m_attachmentsFolder = settings.value(KeyAttachmentsFolder).toString();
    m_hasNotifications = settings.value(KeyNotifications).toBool();
    m_hasUserStatus = settings.value(KeyUserStatus).toBool();
    m_pushWebsocket = settings.value(KeyPushWebsocket).toString();
    emit accountChanged();

    if (m_server.isEmpty() || m_loginName.isEmpty()) {
        setState(LoggedOut);
        return;
    }
    loadPassword();
}

// The stored password. When it cannot be read the account is kept, not
// forgotten: after a restart the keyring stays locked until the phone is
// unlocked, and the app may have been started before that (for
// notifications). It is tried again, at once when the app comes to the
// front; the user can give up with startOver().
void Account::loadPassword()
{
    if (m_state != Restoring)
        return;
    m_secrets->load([this](bool ok, const QByteArray &data, const QString &error) {
        if (m_state != Restoring)
            return;
        if (!ok || data.isEmpty()) {
            ++m_restoreAttempts;
            m_restoreDetail = error.isEmpty() ? QStringLiteral("no password") : error;
            const int seconds = qMin(5 * m_restoreAttempts, 60);
            qInfo() << "account: password not readable yet (" << m_restoreDetail << "), again in" << seconds << "s";
            m_restoreTimer.start(seconds * 1000);
            emit restoreChanged();
            return;
        }
        m_restoreTimer.stop();
        const bool waited = m_restoreAttempts > 0;
        m_restoreAttempts = 0;
        m_restoreDetail.clear();
        if (waited)
            emit restoreChanged();
        m_password = QString::fromUtf8(data);
        AuthNetworkFactory::setCredentials(m_server, m_loginName, m_password);
        setState(LoggedIn);
        // Refresh what Talk can do quietly; no network is fine
        check(m_server, m_loginName, m_password, false);
    });
}

void Account::login(const QString &address)
{
    if (m_state != LoggedOut)
        return;
    clearError();
    const QString server = normalize(address);
    if (server.isEmpty()) {
        fail(BadAddress);
        return;
    }
    m_lastServer = server;
    QSettings().setValue(KeyLastServer, server);
    emit accountChanged();

    ++m_generation;
    setState(Starting);
    QNetworkRequest req = request(server + QStringLiteral("/index.php/login/v2"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    m_reply = m_net->post(req, QByteArray());
    finished(m_reply, [this](int status, const QJsonObject &json) {
        const QJsonObject pollObject = json.value(QStringLiteral("poll")).toObject();
        const QString login = json.value(QStringLiteral("login")).toString();
        const QString token = pollObject.value(QStringLiteral("token")).toString();
        const QString endpoint = pollObject.value(QStringLiteral("endpoint")).toString();
        if (status == 0) {
            setState(LoggedOut);
            return;
        }
        if (status != 200 || login.isEmpty() || token.isEmpty() || endpoint.isEmpty()) {
            fail(NotAServer, QString::number(status));
            setState(LoggedOut);
            return;
        }
        m_pollToken = token;
        m_pollEndpoint = endpoint;
        m_loginUrl = login;
        emit loginUrlChanged();
        m_waited.start();
        setState(Waiting);
        emit openBrowser(login);
        m_pollTimer.start();
    });
}

void Account::loginWithLink(const QString &link)
{
    if (m_state != LoggedOut)
        return;
    clearError();
    QString server, loginName, password;
    if (!LoginLink::parse(link, &server, &loginName, &password)) {
        fail(BadLink);
        return;
    }
    server = normalize(server);
    if (server.isEmpty()) {
        fail(BadLink);
        return;
    }
    m_lastServer = server;
    QSettings().setValue(KeyLastServer, server);
    emit accountChanged();
    ++m_generation;
    setState(Checking);
    check(server, loginName, password, true);
}

QVariantMap Account::describeLink(const QString &link) const
{
    QString server, loginName;
    if (!LoginLink::parse(link, &server, &loginName, nullptr))
        return QVariantMap();
    server = normalize(server);
    if (server.isEmpty())
        return QVariantMap();
    QVariantMap map;
    map.insert(QStringLiteral("server"), server);
    map.insert(QStringLiteral("host"), QUrl(server).host());
    map.insert(QStringLiteral("user"), loginName);
    return map;
}

void Account::poll()
{
    if (m_state != Waiting)
        return;
    if (m_waited.elapsed() > LoginTimeout) {
        cancel();
        fail(TimedOut);
        return;
    }
    QNetworkRequest req = request(m_pollEndpoint);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    QUrlQuery body;
    body.addQueryItem(QStringLiteral("token"), m_pollToken);
    m_reply = m_net->post(req, body.toString(QUrl::FullyEncoded).toUtf8());
    finished(m_reply, [this](int status, const QJsonObject &json) {
        if (status == 404 || status == 0) {
            // 404: the user has not granted access yet. A network error
            // while waiting (the phone switched to the browser) is retried.
            if (status == 0)
                clearError();
            m_pollTimer.start();
            return;
        }
        if (status != 200) {
            fail(ServerError, QString::number(status));
            cancel();
            return;
        }
        const QString server = json.value(QStringLiteral("server")).toString();
        const QString loginName = json.value(QStringLiteral("loginName")).toString();
        const QString password = json.value(QStringLiteral("appPassword")).toString();
        m_loginUrl.clear();
        emit loginUrlChanged();
        m_pollToken.clear();
        if (server.isEmpty() || loginName.isEmpty() || password.isEmpty()) {
            fail(ServerError, QString::number(status));
            setState(LoggedOut);
            return;
        }
        setState(Checking);
        check(normalize(server), loginName, password, true);
    });
}

void Account::cancel()
{
    if (m_state != Starting && m_state != Waiting && m_state != Checking)
        return;
    ++m_generation;
    m_pollTimer.stop();
    if (m_reply)
        m_reply->abort();
    m_pollToken.clear();
    m_loginUrl.clear();
    emit loginUrlChanged();
    setState(LoggedOut);
}

// Reads the capabilities and the user. fresh = right after logging in:
// then a server without Talk is an error and the new password is revoked.
void Account::check(const QString &server, const QString &loginName, const QString &password, bool fresh)
{
    QNetworkReply *reply = m_net->get(authRequest(server,
            QStringLiteral("/ocs/v2.php/cloud/capabilities?format=json"), loginName, password));
    if (fresh)
        m_reply = reply;
    finished(reply, [this, server, loginName, password, fresh](int status, const QJsonObject &json) {
        if (status == 0) {
            if (fresh)
                setState(LoggedOut);
            else
                clearError();   // offline at start: keep the stored account
            return;
        }
        if (status == 401) {
            if (fresh) {
                fail(Refused);
                setState(LoggedOut);
            } else if (!m_unauthorizedOnce) {
                // Once could be the server's hiccup (or its brute-force
                // protection): ask again before giving up the account
                m_unauthorizedOnce = true;
                qInfo() << "account: 401 at start, asking again in 30 s";
                QTimer::singleShot(30000, this, [this, server, loginName, password]() {
                    if (m_state == LoggedIn && m_server == server && m_password == password)
                        check(server, loginName, password, false);
                });
            } else {
                // The app password was revoked on the server
                m_secrets->remove([](bool, const QString &) {});
                forget();
                fail(AccessRevoked);
                setState(LoggedOut);
            }
            return;
        }
        const QJsonObject data = json.value(QStringLiteral("ocs")).toObject()
                .value(QStringLiteral("data")).toObject();
        if (status != 200 || data.isEmpty()) {
            if (fresh) {
                fail(ServerError, QString::number(status));
                setState(LoggedOut);
            }
            return;
        }
        // Talk leaves out "spreed" for users it does not allow (group
        // restrictions), so a missing entry means "no Talk for you"
        const QJsonObject spreed = data.value(QStringLiteral("capabilities")).toObject()
                .value(QStringLiteral("spreed")).toObject();
        QStringList features;
        for (const QJsonValue &value : spreed.value(QStringLiteral("features")).toArray())
            features << value.toString();
        const Error problem = spreed.isEmpty() || features.isEmpty() ? NoTalk
                : !features.contains(RequiredFeature) ? TalkTooOld : NoError;
        if (problem != NoError) {
            if (fresh) {
                revokeAndForget(server, loginName, password);
                fail(problem);
                setState(LoggedOut);
            } else {
                clearTalk();
                emit accountChanged();
                fail(problem);
            }
            return;
        }
        m_unauthorizedOnce = false;
        m_server = server;
        m_loginName = loginName;
        m_password = password;
        AuthNetworkFactory::setCredentials(m_server, m_loginName, m_password);
        // Not in Talk's capability docs, but newer servers send it; empty shows "–"
        m_talkVersion = spreed.value(QStringLiteral("version")).toString();
        m_talkFeatures = features;
        const QJsonObject config = spreed.value(QStringLiteral("config")).toObject();
        const QJsonObject call = config.value(QStringLiteral("call")).toObject();
        const QJsonObject conversations = config.value(QStringLiteral("conversations")).toObject();
        const QJsonObject attachments = config.value(QStringLiteral("attachments")).toObject();
        const QJsonObject chat = config.value(QStringLiteral("chat")).toObject();
        // Older servers leave out a setting when it has its default
        m_callsEnabled = call.value(QStringLiteral("enabled")).toBool(true);
        m_canCreateConversations = conversations.value(QStringLiteral("can-create")).toBool(true);
        m_attachmentsAllowed = attachments.value(QStringLiteral("allowed")).toBool(true);
        m_attachmentsFolder = attachments.value(QStringLiteral("folder")).toString();
        m_maxMessageLength = chat.value(QStringLiteral("max-length")).toInt(32000);
        m_typingPrivacy = chat.value(QStringLiteral("typing-privacy")).toInt(0);
        const QJsonObject capabilities = data.value(QStringLiteral("capabilities")).toObject();
        m_hasNotifications = capabilities.contains(QStringLiteral("notifications"));
        m_hasUserStatus = capabilities.value(QStringLiteral("user_status")).toObject()
                .value(QStringLiteral("enabled")).toBool();
        // notify_push: only when it pushes notifications (not just files)
        const QJsonObject push = capabilities.value(QStringLiteral("notify_push")).toObject();
        bool pushesNotifications = false;
        for (const QJsonValue &type : push.value(QStringLiteral("type")).toArray())
            pushesNotifications |= type.toString() == QStringLiteral("notifications");
        m_pushWebsocket = pushesNotifications
                ? push.value(QStringLiteral("endpoints")).toObject().value(QStringLiteral("websocket")).toString()
                : QString();
        m_serverVersion = data.value(QStringLiteral("version")).toObject()
                .value(QStringLiteral("string")).toString();
        if (m_displayName.isEmpty())
            m_displayName = loginName;
        if (m_userId.isEmpty())
            m_userId = loginName;
        emit accountChanged();

        // Who am I: the user id and the name to show
        QNetworkReply *user = m_net->get(authRequest(server,
                QStringLiteral("/ocs/v2.php/cloud/user?format=json"), loginName, password));
        finished(user, [this](int status, const QJsonObject &json) {
            if (status == 0) {
                clearError();
                return;
            }
            const QJsonObject data = json.value(QStringLiteral("ocs")).toObject()
                    .value(QStringLiteral("data")).toObject();
            if (status == 200 && !data.isEmpty()) {
                m_userId = data.value(QStringLiteral("id")).toString(m_userId);
                m_displayName = data.value(QStringLiteral("displayname")).toString(m_displayName);
                emit accountChanged();
                save();
            }
        });

        if (!fresh) {
            save();
            return;
        }
        const int generation = m_generation;
        m_secrets->store(password.toUtf8(), [this, server, loginName, password, generation](bool ok, const QString &error) {
            if (generation != m_generation) {
                // Cancelled while storing: do not keep the new password
                m_secrets->remove([](bool, const QString &) {});
                revokeAndForget(server, loginName, password);
                forget();
                return;
            }
            if (!ok) {
                revokeAndForget(server, loginName, password);
                forget();
                fail(SecretsError, error);
                setState(LoggedOut);
                return;
            }
            save();
            setState(LoggedIn);
        });
    });
}

QNetworkRequest Account::apiRequest(const QString &path) const
{
    return authRequest(m_server, path, m_loginName, m_password);
}

void Account::save()
{
    QSettings settings;
    settings.setValue(KeyServer, m_server);
    settings.setValue(KeyLoginName, m_loginName);
    settings.setValue(KeyUserId, m_userId);
    settings.setValue(KeyDisplayName, m_displayName);
    settings.setValue(KeyServerVersion, m_serverVersion);
    settings.setValue(KeyTalkVersion, m_talkVersion);
    settings.setValue(KeyTalkFeatures, m_talkFeatures);
    settings.setValue(KeyCallsEnabled, m_callsEnabled);
    settings.setValue(KeyCanCreate, m_canCreateConversations);
    settings.setValue(KeyAttachments, m_attachmentsAllowed);
    settings.setValue(KeyMaxLength, m_maxMessageLength);
    settings.setValue(KeyTypingPrivacy, m_typingPrivacy);
    settings.setValue(KeyAttachmentsFolder, m_attachmentsFolder);
    settings.setValue(KeyNotifications, m_hasNotifications);
    settings.setValue(KeyUserStatus, m_hasUserStatus);
    settings.setValue(KeyPushWebsocket, m_pushWebsocket);
}

void Account::forget()
{
    QSettings settings;
    settings.remove(KeyServer);
    settings.remove(KeyLoginName);
    settings.remove(KeyUserId);
    settings.remove(KeyDisplayName);
    settings.remove(KeyServerVersion);
    settings.remove(KeyTalkVersion);
    settings.remove(KeyTalkFeatures);
    settings.remove(KeyCallsEnabled);
    settings.remove(KeyCanCreate);
    settings.remove(KeyAttachments);
    settings.remove(KeyMaxLength);
    settings.remove(KeyAttachmentsFolder);
    settings.remove(KeyNotifications);
    settings.remove(KeyUserStatus);
    settings.remove(KeyPushWebsocket);
    m_server.clear();
    m_loginName.clear();
    m_password.clear();
    AuthNetworkFactory::setCredentials(QString(), QString(), QString());
    m_userId.clear();
    m_displayName.clear();
    m_serverVersion.clear();
    clearTalk();
    emit accountChanged();
}

void Account::clearTalk()
{
    m_talkVersion.clear();
    m_talkFeatures.clear();
    m_callsEnabled = false;
    m_canCreateConversations = false;
    m_attachmentsAllowed = false;
    m_maxMessageLength = 0;
    m_typingPrivacy = 0;
    m_attachmentsFolder.clear();
    m_hasNotifications = false;
    m_hasUserStatus = false;
    m_pushWebsocket.clear();
}

// Asks the server to delete the app password; the answer is not awaited.
void Account::revokeAndForget(const QString &server, const QString &loginName, const QString &password)
{
    QNetworkReply *reply = m_net->sendCustomRequest(authRequest(server,
            QStringLiteral("/ocs/v2.php/core/apppassword"), loginName, password), "DELETE");
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
}

void Account::startOver()
{
    if (m_state != Restoring)
        return;
    m_restoreTimer.stop();
    m_restoreAttempts = 0;
    m_restoreDetail.clear();
    m_secrets->remove([](bool, const QString &) {});
    forget();
    emit restoreChanged();
    setState(LoggedOut);
}

void Account::logout()
{
    if (m_state != LoggedIn)
        return;
    clearError();
    ++m_generation;
    setState(LoggingOut);
    QNetworkReply *reply = m_net->sendCustomRequest(authRequest(m_server,
            QStringLiteral("/ocs/v2.php/core/apppassword"), m_loginName, m_password), "DELETE");
    // Log out on the phone whatever the server answers: without network the
    // password stays on the server, and the user can revoke it there.
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_secrets->remove([this](bool, const QString &) {
            forget();
            setState(LoggedOut);
        });
    });
}
