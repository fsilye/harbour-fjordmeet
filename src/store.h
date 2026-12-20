// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_STORE_H
#define FJORDMEET_STORE_H

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVector>

// The local database (SQLite): the conversations as the server last sent
// them, so the list shows at once when the app starts, also offline.
// Messages come here in later versions. One database per account; it is
// deleted on logout.
class Store
{
public:
    // Talk's conversation types (the "type" field of a room)
    enum Type {
        OneToOne = 1,
        Group = 2,
        Public = 3,
        Changelog = 4,
        FormerOneToOne = 5,
        NoteToSelf = 6
    };

    struct Conversation {
        QString token;
        int type = 0;
        QString name;            // for one-to-one: the other user's id
        QString displayName;
        int unread = 0;
        bool unreadMention = false;
        bool unreadMentionDirect = false;   // @you, not @all
        bool favorite = false;
        bool hasCall = false;
        bool archived = false;
        bool readOnly = false;
        qint64 lastActivity = 0;  // seconds since 1970
        QString lastActor;        // who wrote the last message, empty if a system message
        bool lastActorIsMe = false;
        QString lastText;         // the last message as plain text, placeholders filled in
        bool lastDeleted = false; // the last message was deleted
        QString avatarVersion;
        QString status;           // the other user's status in one-to-one: online, away, dnd, offline
    };

    static Store &instance();

    // Opens the database for this account; a database of another account
    // is wiped first
    bool open(const QString &server, const QString &user);
    void close();
    // Closes and deletes the database (logout)
    void remove();
    bool isOpen() const;

    QString meta(const QString &key) const;
    void setMeta(const QString &key, const QString &value);

    QVector<Conversation> conversations() const;
    // Replaces the conversations with what the server sent (GET v4/room)
    void saveConversations(const QJsonArray &rooms, const QString &me);

    // A message as one line of plain text: {placeholders} replaced by the
    // names in messageParameters, line breaks as spaces. Public for tests.
    static QString plainText(const QJsonObject &message);

private:
    Store() = default;
    bool migrate();
    QString path() const;
};

#endif
