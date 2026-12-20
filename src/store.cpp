// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringList>
#include <QVariant>

Q_LOGGING_CATEGORY(lcStore, "fjordmeet.store", QtInfoMsg)

namespace {
const QString Connection = QStringLiteral("fjordmeet");
const int SchemaVersion = 3;   // 1: conversations; 2: messages; 3: outbox

QSqlDatabase db()
{
    return QSqlDatabase::database(Connection, false);
}

bool exec(QSqlQuery &query)
{
    if (!query.exec()) {
        qCWarning(lcStore) << "query failed:" << query.lastError().text() << query.lastQuery();
        return false;
    }
    return true;
}

bool exec(const QString &sql)
{
    QSqlQuery query(db());
    if (!query.exec(sql)) {
        qCWarning(lcStore) << "query failed:" << query.lastError().text() << sql;
        return false;
    }
    return true;
}

QString str(const QJsonObject &object, const char *key)
{
    return object.value(QLatin1String(key)).toString();
}

// Talk sends some numbers as strings on some servers
qint64 number(const QJsonObject &object, const char *key)
{
    const QJsonValue value = object.value(QLatin1String(key));
    return value.isString() ? value.toString().toLongLong() : qint64(value.toDouble());
}

bool flag(const QJsonObject &object, const char *key)
{
    const QJsonValue value = object.value(QLatin1String(key));
    return value.isBool() ? value.toBool() : value.toDouble() != 0;
}
}

Store &Store::instance()
{
    static Store store;
    return store;
}

QString Store::path() const
{
    // ~/.local/share/io.github.fsilye/harbour-fjordmeet: Sailjail allows it
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
            + QStringLiteral("/fjordmeet.sqlite");
}

bool Store::isOpen() const
{
    return db().isOpen();
}

bool Store::open(const QString &server, const QString &user)
{
    const QString account = user + QLatin1Char('@') + server;
    if (isOpen()) {
        if (meta(QStringLiteral("account")) == account)
            return true;
        remove();
    }
    QDir().mkpath(QFileInfo(path()).absolutePath());
    QSqlDatabase database = QSqlDatabase::contains(Connection)
            ? QSqlDatabase::database(Connection, false)
            : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), Connection);
    database.setDatabaseName(path());
    if (!database.open()) {
        qCWarning(lcStore) << "cannot open" << path() << database.lastError().text();
        return false;
    }
    exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    if (!migrate()) {
        close();
        return false;
    }
    const QString stored = meta(QStringLiteral("account"));
    if (!stored.isEmpty() && stored != account) {
        qCInfo(lcStore) << "database of another account: starting afresh";
        remove();
        return open(server, user);
    }
    setMeta(QStringLiteral("account"), account);
    return true;
}

void Store::close()
{
    if (QSqlDatabase::contains(Connection)) {
        {
            QSqlDatabase database = QSqlDatabase::database(Connection, false);
            database.close();
        }
        QSqlDatabase::removeDatabase(Connection);
    }
}

void Store::remove()
{
    close();
    QFile::remove(path());
    QFile::remove(path() + QStringLiteral("-wal"));
    QFile::remove(path() + QStringLiteral("-shm"));
}

bool Store::migrate()
{
    QSqlQuery query(db());
    query.exec(QStringLiteral("PRAGMA user_version"));
    const int version = query.next() ? query.value(0).toInt() : 0;
    if (version == SchemaVersion)
        return true;
    if (version > SchemaVersion) {
        // Made by a newer FjordMeet: start afresh rather than guess
        exec(QStringLiteral("DROP TABLE IF EXISTS outbox"));
        exec(QStringLiteral("DROP TABLE IF EXISTS messages"));
        exec(QStringLiteral("DROP TABLE IF EXISTS conversations"));
        exec(QStringLiteral("DROP TABLE IF EXISTS meta"));
    }
    QSqlDatabase database = db();
    database.transaction();
    const bool ok =
        exec(QStringLiteral("CREATE TABLE IF NOT EXISTS meta (key TEXT PRIMARY KEY, value TEXT)"))
        && exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS conversations ("
            " token TEXT PRIMARY KEY, type INTEGER, name TEXT, display_name TEXT,"
            " unread INTEGER, mention INTEGER, mention_direct INTEGER, favorite INTEGER,"
            " has_call INTEGER, archived INTEGER, read_only INTEGER, last_activity INTEGER,"
            " last_actor TEXT, last_actor_me INTEGER, last_text TEXT, last_deleted INTEGER,"
            " avatar_version TEXT, status TEXT)"))
        && exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS messages ("
            " token TEXT, id INTEGER, timestamp INTEGER, json TEXT, PRIMARY KEY (token, id))"))
        && exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS outbox ("
            " reference_id TEXT PRIMARY KEY, token TEXT, text TEXT, reply_to INTEGER,"
            " parent_actor TEXT, parent_text TEXT, created INTEGER, failed INTEGER,"
            " attempts INTEGER, error TEXT)"))
        && exec(QStringLiteral("PRAGMA user_version = %1").arg(SchemaVersion));
    if (ok)
        database.commit();
    else
        database.rollback();
    return ok;
}

QString Store::meta(const QString &key) const
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral("SELECT value FROM meta WHERE key = ?"));
    query.addBindValue(key);
    return exec(query) && query.next() ? query.value(0).toString() : QString();
}

void Store::setMeta(const QString &key, const QString &value)
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO meta (key, value) VALUES (?, ?)"));
    query.addBindValue(key);
    query.addBindValue(value);
    exec(query);
}

QString Store::plainText(const QJsonObject &message)
{
    QString text = str(message, "message");
    const QJsonObject parameters = message.value(QStringLiteral("messageParameters")).toObject();
    // {actor}, {user}, {file}, {mention-user1} ...: the name the server gives
    static const QRegularExpression placeholder(QStringLiteral("\\{([a-zA-Z0-9_-]+)\\}"));
    QString result;
    int last = 0;
    QRegularExpressionMatchIterator it = placeholder.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        result += text.midRef(last, match.capturedStart() - last);
        const QJsonObject parameter = parameters.value(match.captured(1)).toObject();
        const QString name = str(parameter, "name");
        if (parameter.isEmpty() || name.isEmpty()) {
            result += match.captured(0);   // not a placeholder after all
        } else {
            const QString type = str(parameter, "type");
            const bool person = type == QStringLiteral("user") || type == QStringLiteral("guest")
                    || type == QStringLiteral("user-group") || type == QStringLiteral("call");
            // A mention in a chat message reads "@Kari"; system messages name people plainly
            const bool mention = match.captured(1).startsWith(QStringLiteral("mention"));
            result += (person && mention ? QStringLiteral("@") : QString()) + name;
        }
        last = match.capturedEnd();
    }
    result += text.midRef(last);
    return result.simplified();
}

void Store::saveConversations(const QJsonArray &rooms, const QString &me)
{
    if (!isOpen())
        return;
    QSqlDatabase database = db();
    database.transaction();
    exec(QStringLiteral("DELETE FROM conversations"));
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO conversations (token, type, name, display_name, unread, mention,"
        " mention_direct, favorite, has_call, archived, read_only, last_activity, last_actor,"
        " last_actor_me, last_text, last_deleted, avatar_version, status)"
        " VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    for (const QJsonValue &value : rooms) {
        const QJsonObject room = value.toObject();
        const QString token = str(room, "token");
        if (token.isEmpty())
            continue;
        const QJsonObject last = room.value(QStringLiteral("lastMessage")).toObject();
        const bool system = !str(last, "systemMessage").isEmpty();
        const bool deleted = str(last, "messageType") == QStringLiteral("comment_deleted");
        const QString actorId = str(last, "actorId");
        const bool isMe = !last.isEmpty() && str(last, "actorType") == QStringLiteral("users")
                && actorId == me;
        query.addBindValue(token);
        query.addBindValue(int(number(room, "type")));
        query.addBindValue(str(room, "name"));
        query.addBindValue(str(room, "displayName"));
        query.addBindValue(int(number(room, "unreadMessages")));
        query.addBindValue(flag(room, "unreadMention"));
        query.addBindValue(flag(room, "unreadMentionDirect"));
        query.addBindValue(flag(room, "isFavorite"));
        query.addBindValue(flag(room, "hasCall"));
        query.addBindValue(flag(room, "isArchived"));
        query.addBindValue(number(room, "readOnly") == 1);
        query.addBindValue(number(room, "lastActivity"));
        query.addBindValue(system || last.isEmpty() ? QString() : str(last, "actorDisplayName"));
        query.addBindValue(isMe && !system);
        // A deleted message: the app says so in its own words
        query.addBindValue(deleted ? QString() : plainText(last));
        query.addBindValue(deleted);
        query.addBindValue(room.value(QStringLiteral("avatarVersion")).toVariant().toString());
        query.addBindValue(str(room, "status"));
        exec(query);
    }
    // The messages of conversations the user has left
    exec(QStringLiteral("DELETE FROM messages WHERE token NOT IN (SELECT token FROM conversations)"));
    exec(QStringLiteral("DELETE FROM outbox WHERE token NOT IN (SELECT token FROM conversations)"));
    database.commit();
}

QVector<Store::Conversation> Store::conversations() const
{
    QVector<Conversation> result;
    if (!isOpen())
        return result;
    QSqlQuery query(db());
    query.prepare(QStringLiteral(
        "SELECT token, type, name, display_name, unread, mention, mention_direct, favorite,"
        " has_call, archived, read_only, last_activity, last_actor, last_actor_me, last_text,"
        " last_deleted, avatar_version, status FROM conversations"
        " ORDER BY favorite DESC, last_activity DESC, display_name"));
    if (!exec(query))
        return result;
    while (query.next()) {
        Conversation c;
        c.token = query.value(0).toString();
        c.type = query.value(1).toInt();
        c.name = query.value(2).toString();
        c.displayName = query.value(3).toString();
        c.unread = query.value(4).toInt();
        c.unreadMention = query.value(5).toBool();
        c.unreadMentionDirect = query.value(6).toBool();
        c.favorite = query.value(7).toBool();
        c.hasCall = query.value(8).toBool();
        c.archived = query.value(9).toBool();
        c.readOnly = query.value(10).toBool();
        c.lastActivity = query.value(11).toLongLong();
        c.lastActor = query.value(12).toString();
        c.lastActorIsMe = query.value(13).toBool();
        c.lastText = query.value(14).toString();
        c.lastDeleted = query.value(15).toBool();
        c.avatarVersion = query.value(16).toString();
        c.status = query.value(17).toString();
        result << c;
    }
    return result;
}

bool Store::isHiddenSystemMessage(const QJsonObject &message)
{
    static const QStringList hidden = {
        QStringLiteral("reaction"), QStringLiteral("reaction_deleted"), QStringLiteral("reaction_revoked"),
        QStringLiteral("message_deleted"), QStringLiteral("message_edited"), QStringLiteral("poll_voted"),
    };
    return hidden.contains(str(message, "systemMessage"));
}

void Store::saveMessages(const QString &token, const QJsonArray &messages)
{
    if (!isOpen())
        return;
    QSqlDatabase database = db();
    database.transaction();
    QSqlQuery insert(database);
    insert.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO messages (token, id, timestamp, json) VALUES (?, ?, ?, ?)"));
    QSqlQuery update(database);
    update.prepare(QStringLiteral("UPDATE messages SET json = ? WHERE token = ? AND id = ?"));
    auto json = [](const QJsonObject &object) {
        return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
    };
    for (const QJsonValue &value : messages) {
        const QJsonObject message = value.toObject();
        const qint64 id = number(message, "id");
        if (id <= 0)
            continue;
        if (isHiddenSystemMessage(message)) {
            // The message that was changed, as it is now; only if we have it
            const QJsonObject parent = message.value(QStringLiteral("parent")).toObject();
            const qint64 parentId = number(parent, "id");
            if (parentId > 0) {
                update.addBindValue(json(parent));
                update.addBindValue(token);
                update.addBindValue(parentId);
                exec(update);
            }
            continue;
        }
        insert.addBindValue(token);
        insert.addBindValue(id);
        insert.addBindValue(number(message, "timestamp"));
        insert.addBindValue(json(message));
        exec(insert);
    }
    database.commit();
}

QVector<QJsonObject> Store::messages(const QString &token) const
{
    QVector<QJsonObject> result;
    if (!isOpen())
        return result;
    QSqlQuery query(db());
    query.setForwardOnly(true);
    query.prepare(QStringLiteral("SELECT json FROM messages WHERE token = ? ORDER BY id DESC"));
    query.addBindValue(token);
    if (!exec(query))
        return result;
    while (query.next())
        result << QJsonDocument::fromJson(query.value(0).toString().toUtf8()).object();
    return result;
}

void Store::removeMessages(const QString &token)
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral("DELETE FROM messages WHERE token = ?"));
    query.addBindValue(token);
    exec(query);
}

qint64 Store::newestMessageId(const QString &token) const
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral("SELECT MAX(id) FROM messages WHERE token = ?"));
    query.addBindValue(token);
    return exec(query) && query.next() ? query.value(0).toLongLong() : 0;
}

qint64 Store::oldestMessageId(const QString &token) const
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral("SELECT MIN(id) FROM messages WHERE token = ?"));
    query.addBindValue(token);
    return exec(query) && query.next() ? query.value(0).toLongLong() : 0;
}

QVector<Store::Outgoing> Store::outbox(const QString &token) const
{
    QVector<Outgoing> result;
    if (!isOpen())
        return result;
    QSqlQuery query(db());
    query.prepare(QStringLiteral(
        "SELECT reference_id, token, text, reply_to, parent_actor, parent_text, created, failed,"
        " attempts, error FROM outbox WHERE ? OR token = ? ORDER BY created, rowid"));
    query.addBindValue(token.isEmpty());
    query.addBindValue(token.isNull() ? QStringLiteral("") : token);
    if (!exec(query))
        return result;
    while (query.next()) {
        Outgoing m;
        m.referenceId = query.value(0).toString();
        m.token = query.value(1).toString();
        m.text = query.value(2).toString();
        m.replyTo = query.value(3).toLongLong();
        m.parentActor = query.value(4).toString();
        m.parentText = query.value(5).toString();
        m.created = query.value(6).toLongLong();
        m.failed = query.value(7).toBool();
        m.attempts = query.value(8).toInt();
        m.error = query.value(9).toString();
        result << m;
    }
    return result;
}

void Store::addOutgoing(const Outgoing &m)
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO outbox (reference_id, token, text, reply_to, parent_actor,"
        " parent_text, created, failed, attempts, error) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    query.addBindValue(m.referenceId);
    query.addBindValue(m.token);
    query.addBindValue(m.text);
    query.addBindValue(m.replyTo);
    query.addBindValue(m.parentActor);
    query.addBindValue(m.parentText);
    query.addBindValue(m.created);
    query.addBindValue(m.failed);
    query.addBindValue(m.attempts);
    query.addBindValue(m.error);
    exec(query);
}

void Store::updateOutgoing(const Outgoing &m)
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral(
        "UPDATE outbox SET failed = ?, attempts = ?, error = ? WHERE reference_id = ?"));
    query.addBindValue(m.failed);
    query.addBindValue(m.attempts);
    query.addBindValue(m.error);
    query.addBindValue(m.referenceId);
    exec(query);
}

void Store::removeOutgoing(const QString &referenceId)
{
    QSqlQuery query(db());
    query.prepare(QStringLiteral("DELETE FROM outbox WHERE reference_id = ?"));
    query.addBindValue(referenceId);
    exec(query);
}
