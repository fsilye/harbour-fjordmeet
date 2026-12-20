// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_CHATMODEL_H
#define FJORDMEET_CHATMODEL_H

#include <QAbstractListModel>
#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QPointer>
#include <QVariantList>
#include <QVector>

#include "messageformat.h"
#include "store.h"
#include <functional>

#include <QNetworkReply>
#include <QTimer>

// One conversation's messages (mockup B), newest first, for a ListView
// that grows upwards (verticalLayoutDirection: ListView.BottomToTop).
// Shows what the database has at once, then fetches the newest messages;
// fetchOlder() pages backwards, 100 messages at a time. Fetching the
// newest messages also moves the user's read marker, as in Talk itself.
// While active, new messages come by long polling (lookIntoFuture=1, 30
// seconds), as Talk does without its signaling server; messages that
// arrive mark the conversation as read. The X-Chat-Last-Common-Read header
// tells which of the user's messages everybody has read.
// testMessages > 0 fills the model with made-up messages and no network,
// to measure scrolling (stop point 1).
class ChatModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY tokenChanged)
    Q_PROPERTY(int testMessages READ testMessages WRITE setTestMessages NOTIFY tokenChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool loadingOlder READ loadingOlder NOTIFY loadingChanged)
    // The first message of the conversation is in the model
    Q_PROPERTY(bool atBeginning READ atBeginning NOTIFY atBeginningChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    // The page is shown and the app is in front: listen for new messages
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    // Listening for new messages right now
    Q_PROPERTY(bool listening READ listening NOTIFY listeningChanged)
    // Theme colours for the styled text, set from QML
    Q_PROPERTY(QString linkColor READ linkColor WRITE setLinkColor NOTIFY colorsChanged)
    Q_PROPERTY(QString mentionColor READ mentionColor WRITE setMentionColor NOTIFY colorsChanged)
    Q_PROPERTY(QString secondaryColor READ secondaryColor WRITE setSecondaryColor NOTIFY colorsChanged)

public:
    enum Error { NoError, NetworkError, ServerError };
    Q_ENUM(Error)

    enum Roles {
        IdRole = Qt::UserRole + 1,
        ActorTypeRole,
        ActorIdRole,
        ActorNameRole,
        MineRole,          // written by the user
        SystemRole,        // a system message ("Kari added Ola")
        TextRole,          // styled text (Text.StyledText)
        TimestampRole,     // QDateTime
        DayBreakRole,      // the first message of its day: show the day above it
        GroupedRole,       // same writer as the message before, within 5 minutes: no name and picture
        DeletedRole,
        EditedRole,
        ReactionsRole,     // [{emoji, count, self}]
        HasParentRole,     // a reply: the quoted message follows
        ParentActorRole,
        ParentTextRole,    // plain text, empty if deleted
        ParentDeletedRole,
        ReadStatusRole,    // the user's own messages: 0 unknown, 1 sent, 2 read by everybody
        PendingRole,       // 0 sent, 1 waiting in the outbox, 2 refused by the server
        ReferenceIdRole,   // for messages in the outbox
        HasFileRole,       // shares a file: not editable here
        FileRole,          // {id, name, path, mime, size, preview, width, height, link} or empty
        VoiceRole,         // a voice message
        FileOnlyRole,      // the text is only the file: show the file, not its name as text
        PollRole           // {id, name} of a poll (0.10), or empty
    };

    explicit ChatModel(QObject *parent = nullptr);
    ~ChatModel();

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString token() const { return m_token; }
    void setToken(const QString &token);
    int testMessages() const { return m_testMessages; }
    void setTestMessages(int count);
    bool loading() const { return m_reply != nullptr && !m_older; }
    bool loadingOlder() const { return m_reply != nullptr && m_older; }
    bool atBeginning() const { return m_atBeginning; }
    Error error() const { return m_error; }
    QString errorDetail() const { return m_errorDetail; }
    QString linkColor() const { return m_colors.link; }
    QString mentionColor() const { return m_colors.mention; }
    QString secondaryColor() const { return m_colors.secondary; }
    void setLinkColor(const QString &color);
    void setMentionColor(const QString &color);
    void setSecondaryColor(const QString &color);
    bool active() const { return m_active; }
    void setActive(bool active);
    bool listening() const { return m_pollReply != nullptr; }

    // Fetches the newest messages
    Q_INVOKABLE void refresh();
    // Fetches the 100 messages before the oldest one shown
    Q_INVOKABLE void fetchOlder();

    // Writing (0.6). send() goes through the outbox and works offline; the
    // others need the network and report problems with actionFailed().
    Q_INVOKABLE void send(const QString &text, qint64 replyTo);
    Q_INVOKABLE void editMessage(qint64 id, const QString &text);
    Q_INVOKABLE void deleteMessage(qint64 id);
    Q_INVOKABLE void toggleReaction(qint64 id, const QString &emoji);
    // Marks this message and the ones after it as unread
    Q_INVOKABLE void markUnread(qint64 id);
    Q_INVOKABLE void retry(const QString &referenceId);
    Q_INVOKABLE void discard(const QString &referenceId);
    // The message as plain text, for copying
    Q_INVOKABLE QString plainText(qint64 id) const;
    // The message as the user would type it: mentions as @id
    Q_INVOKABLE QString editableText(qint64 id) const;
    // For the quote above the input field
    Q_INVOKABLE QString actorName(qint64 id) const;
    // The text to send when forwarding (0.10): like editableText, with a
    // shared file left as its name
    Q_INVOKABLE QString forwardText(qint64 id) const;
    // The shared file's path in the user's files, for forwarding; empty if none
    Q_INVOKABLE QString filePath(qint64 id) const;
    // Brings a message into the model (0.10, from search and shared items):
    // pages back until it is there, then emits messageShown(row). Gives up
    // with messageNotFound() at the beginning of the conversation.
    Q_INVOKABLE void showMessage(qint64 id);
    Q_INVOKABLE int rowOf(qint64 id) const { return findRow(id); }

signals:
    void tokenChanged();
    void loadingChanged();
    void atBeginningChanged();
    void errorChanged();
    void countChanged();
    void colorsChanged();
    void activeChanged();
    void listeningChanged();
    // Around adding new messages at the bottom, so the page can keep the
    // newest in view or offer to jump to it
    void newestArriving();
    void newestArrived(int count);
    // action: "edit", "delete", "reaction" or "unread"; detail: HTTP status or network error
    void actionFailed(const QString &action, const QString &detail);
    void markedUnread();
    void messageShown(int row);
    void messageNotFound();

private:
    struct Row {
        QJsonObject json;
        qint64 id = 0;
        qint64 timestamp = 0;
        QString actorType;
        QString actorId;
        QString actorName;
        bool system = false;
        bool deleted = false;
        bool mine = false;
        bool edited = false;
        QVariantList reactions;
        bool hasParent = false;
        QString parentActor;
        QString parentText;
        bool parentDeleted = false;
        int pending = 0;
        QString referenceId;
        bool hasFile = false;
        QVariantMap file;
        bool voice = false;
        bool fileOnly = false;
        QVariantMap poll;
        mutable QString html;
        mutable bool htmlReady = false;
    };

    Row makeRow(const QJsonObject &message) const;
    void load();
    void fillTest();
    int findRow(qint64 id) const;      // index, or -1
    qint64 newestId() const;
    int insertPosition(qint64 id) const;
    void neighboursChanged(int row);
    void setAtBeginning(bool value);
    void setError(Error error, const QString &detail);
    void request(bool older);
    void resetColors();
    bool sameDay(qint64 a, qint64 b) const;
    void poll();
    void schedulePoll(int delayMs);
    void stopPolling();
    void readHeaders(QNetworkReply *reply);
    int merge(const QJsonArray &messages, bool countNew);
    Row pendingRow(const Store::Outgoing &message);
    void removePending(const QString &referenceId);
    void action(const QString &name, const QByteArray &verb, const QString &path,
                const QByteArray &body, std::function<void(const QJsonValue &data)> done);
    void updateRow(int row, const QJsonObject &message);

    QVector<Row> m_rows;   // newest first
    QString m_token;
    QString m_me;
    int m_testMessages = 0;
    QPointer<QNetworkReply> m_reply;
    bool m_older = false;
    bool m_atBeginning = false;
    Error m_error = NoError;
    QString m_errorDetail;
    MessageFormat::Colors m_colors;
    bool m_active = false;
    QPointer<QNetworkReply> m_pollReply;
    QTimer m_pollTimer;       // the next poll, after an error with a pause
    QTimer m_pollGuard;       // aborts a poll the network has silently dropped
    int m_failures = 0;
    qint64 m_lastCommonRead = 0;
    QElapsedTimer m_refreshed;   // since the newest messages were last fetched
    qint64 m_pendingSeq = 0;
    qint64 m_seeking = 0;     // showMessage() is paging back to this message
    int m_seekPages = 0;
    void continueSeek();
};

#endif
