// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_CHATMODEL_H
#define FJORDMEET_CHATMODEL_H

#include <QAbstractListModel>
#include <QDateTime>
#include <QJsonObject>
#include <QPointer>
#include <QVariantList>
#include <QVector>

#include "messageformat.h"

#include <QNetworkReply>

// One conversation's messages (mockup B), newest first, for a ListView
// that grows upwards (verticalLayoutDirection: ListView.BottomToTop).
// Shows what the database has at once, then fetches the newest messages;
// fetchOlder() pages backwards, 100 messages at a time. Fetching the
// newest messages also moves the user's read marker, as in Talk itself.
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
        ParentDeletedRole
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

    // Fetches the newest messages
    Q_INVOKABLE void refresh();
    // Fetches the 100 messages before the oldest one shown
    Q_INVOKABLE void fetchOlder();

signals:
    void tokenChanged();
    void loadingChanged();
    void atBeginningChanged();
    void errorChanged();
    void countChanged();
    void colorsChanged();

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
        mutable QString html;
        mutable bool htmlReady = false;
    };

    Row makeRow(const QJsonObject &message) const;
    void load();
    void fillTest();
    void merge(const QJsonArray &messages);
    int findRow(qint64 id) const;      // index, or -1
    int insertPosition(qint64 id) const;
    void neighboursChanged(int row);
    void setAtBeginning(bool value);
    void setError(Error error, const QString &detail);
    void request(bool older);
    void resetColors();
    bool sameDay(qint64 a, qint64 b) const;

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
};

#endif
