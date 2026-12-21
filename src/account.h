// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_ACCOUNT_H
#define FJORDMEET_ACCOUNT_H

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QStringList>
#include <QTimer>
#include <QElapsedTimer>
#include <QPointer>
#include <QJsonObject>
#include <QNetworkRequest>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

class SecretStore;

// The one account FjordMeet talks to. Logging in uses the server's
// Login Flow v2: the browser opens the server's own login page, the app
// asks the server every two seconds until the user has granted access and
// then gets an app password. The password lives in Sailfish Secrets, the
// rest in the app's settings. Only the server's public OCS interfaces are
// used; what Talk can do is read from the capabilities (spreed.features
// and spreed.config).
class Account : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    // Restoring, but the stored password could not be read yet (the
    // keyring is locked until the phone is unlocked after a restart);
    // tried again until it works. restoreDetail: the keyring's error
    Q_PROPERTY(bool waitingForPassword READ waitingForPassword NOTIFY restoreChanged)
    Q_PROPERTY(QString restoreDetail READ restoreDetail NOTIFY restoreChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)
    Q_PROPERTY(QString loginUrl READ loginUrl NOTIFY loginUrlChanged)
    Q_PROPERTY(QString server READ server NOTIFY accountChanged)
    Q_PROPERTY(QString lastServer READ lastServer NOTIFY accountChanged)
    Q_PROPERTY(QString loginName READ loginName NOTIFY accountChanged)
    Q_PROPERTY(QString userId READ userId NOTIFY accountChanged)
    Q_PROPERTY(QString displayName READ displayName NOTIFY accountChanged)
    Q_PROPERTY(QString serverVersion READ serverVersion NOTIFY accountChanged)
    Q_PROPERTY(QString talkVersion READ talkVersion NOTIFY accountChanged)
    Q_PROPERTY(QStringList talkFeatures READ talkFeatures NOTIFY accountChanged)
    Q_PROPERTY(bool callsEnabled READ callsEnabled NOTIFY accountChanged)
    Q_PROPERTY(bool canCreateConversations READ canCreateConversations NOTIFY accountChanged)
    Q_PROPERTY(bool attachmentsAllowed READ attachmentsAllowed NOTIFY accountChanged)
    Q_PROPERTY(int maxMessageLength READ maxMessageLength NOTIFY accountChanged)
    // Where shared files go in the user's files, e.g. "/Talk"
    Q_PROPERTY(QString attachmentsFolder READ attachmentsFolder NOTIFY accountChanged)
    // The server's notifications app, push over websocket (notify_push) and user status
    Q_PROPERTY(bool hasNotifications READ hasNotifications NOTIFY accountChanged)
    Q_PROPERTY(bool hasPush READ hasPush NOTIFY accountChanged)
    Q_PROPERTY(bool hasUserStatus READ hasUserStatus NOTIFY accountChanged)
    // The user's own choice on the server: show and send "is typing" (0.11)
    Q_PROPERTY(bool typingShared READ typingShared NOTIFY accountChanged)

public:
    enum State {
        Restoring,   // reading the stored account at start
        LoggedOut,
        Starting,    // asking the server for a login page
        Waiting,     // the browser is open, waiting for the user
        Checking,    // checking that the server has Talk
        LoggedIn,
        LoggingOut
    };
    Q_ENUM(State)

    enum Error {
        NoError,
        BadAddress,      // the address cannot be a server
        NotAServer,      // no Login Flow v2 at the address
        NetworkError,    // detail: Qt's text
        TimedOut,        // the user did not log in within 20 minutes
        NoTalk,          // logged in, but no Talk for this user on the server
        TalkTooOld,      // Talk without the v4 conversation API (before Talk 12)
        AccessRevoked,   // the app password was removed on the server
        SecretsError,    // detail: the Secrets daemon's text
        ServerError,     // detail: HTTP status
        BadLink,         // the QR code or pasted text is not a login link (0.14)
        Refused          // the server did not take the new app password (401)
    };
    Q_ENUM(Error)

    explicit Account(QObject *parent = nullptr);
    ~Account();

    // The app's one account, for the models QML creates
    static Account *current() { return s_current; }

    State state() const { return m_state; }
    bool loggedIn() const { return m_state == LoggedIn; }
    bool busy() const;
    Error error() const { return m_error; }
    QString errorDetail() const { return m_errorDetail; }
    QString loginUrl() const { return m_loginUrl; }
    QString server() const { return m_server; }
    QString lastServer() const { return m_lastServer; }
    QString loginName() const { return m_loginName; }
    QString userId() const { return m_userId; }
    QString displayName() const { return m_displayName; }
    QString serverVersion() const { return m_serverVersion; }
    QString talkVersion() const { return m_talkVersion; }
    QStringList talkFeatures() const { return m_talkFeatures; }
    bool callsEnabled() const { return m_callsEnabled; }
    bool canCreateConversations() const { return m_canCreateConversations; }
    bool attachmentsAllowed() const { return m_attachmentsAllowed; }
    int maxMessageLength() const { return m_maxMessageLength; }
    bool typingShared() const { return m_talkFeatures.contains(QStringLiteral("typing-privacy")) && m_typingPrivacy == 0; }
    QString attachmentsFolder() const { return m_attachmentsFolder.isEmpty() ? QStringLiteral("/Talk") : m_attachmentsFolder; }
    bool hasNotifications() const { return m_hasNotifications; }
    bool hasPush() const { return !m_pushWebsocket.isEmpty(); }
    bool hasUserStatus() const { return m_hasUserStatus; }
    // notify_push's websocket address, e.g. wss://cloud.example.org/push/ws
    QString pushWebsocket() const { return m_pushWebsocket; }
    // For notify_push, which takes the login over the websocket; C++ only
    QString appPassword() const { return m_password; }

    // Whether the server's Talk has a feature, e.g. "reactions"
    Q_INVOKABLE bool hasFeature(const QString &feature) const { return m_talkFeatures.contains(feature); }

    // A request with the account's login, for path on the account's server
    QNetworkRequest apiRequest(const QString &path) const;
    QNetworkAccessManager *network() const { return m_net; }

    Q_INVOKABLE void login(const QString &address);
    // Logging in with the link in Nextcloud's QR code for an app password
    // (nc://login/user:…&password:…&server:…), 0.14
    Q_INVOKABLE void loginWithLink(const QString &link);
    // The server and user of a login link, {server, host, user}; empty
    // if the text is not one
    Q_INVOKABLE QVariantMap describeLink(const QString &link) const;
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void clearError();
    // Gives up the stored account the password of which cannot be read: log in again
    Q_INVOKABLE void startOver();

    bool waitingForPassword() const { return m_restoreAttempts > 0 && m_state == Restoring; }
    QString restoreDetail() const { return m_restoreDetail; }

signals:
    void stateChanged();
    void errorChanged();
    void loginUrlChanged();
    void accountChanged();
    // The browser should open the server's login page
    void openBrowser(const QString &url);
    void restoreChanged();

private:
    static Account *s_current;
    void restore();
    void loadPassword();
    void setState(State state);
    void fail(Error error, const QString &detail = QString());
    void poll();
    void check(const QString &server, const QString &loginName, const QString &password, bool fresh);
    void save();
    void forget();
    void clearTalk();
    void revokeAndForget(const QString &server, const QString &loginName, const QString &password);

    QNetworkRequest request(const QString &url) const;
    QNetworkRequest authRequest(const QString &server, const QString &path,
                                const QString &loginName, const QString &password) const;
    void finished(QNetworkReply *reply, std::function<void(int status, const QJsonObject &json)> handler);

    QNetworkAccessManager *m_net;
    SecretStore *m_secrets;
    QTimer m_pollTimer;
    QTimer m_restoreTimer;
    int m_restoreAttempts = 0;
    QString m_restoreDetail;
    bool m_unauthorizedOnce = false;   // one 401 at start: asked again before logging out
    QElapsedTimer m_waited;
    QPointer<QNetworkReply> m_reply;
    int m_generation = 0;   // bumped by cancel/logout so late replies are ignored

    State m_state = Restoring;
    Error m_error = NoError;
    QString m_errorDetail;
    QString m_loginUrl;
    QString m_pollEndpoint;
    QString m_pollToken;

    QString m_server;
    QString m_lastServer;
    QString m_loginName;
    QString m_password;
    QString m_userId;
    QString m_displayName;
    QString m_serverVersion;
    QString m_talkVersion;
    QStringList m_talkFeatures;
    bool m_callsEnabled = false;
    bool m_canCreateConversations = false;
    bool m_attachmentsAllowed = false;
    int m_maxMessageLength = 0;
    int m_typingPrivacy = 0;   // chat.typing-privacy: 0 public, 1 private
    QString m_attachmentsFolder;
    bool m_hasNotifications = false;
    bool m_hasUserStatus = false;
    QString m_pushWebsocket;
};

#endif
