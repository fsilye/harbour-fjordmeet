// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chatmodel.h"
#include "account.h"
#include "store.h"
#include "syncengine.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>
#include <algorithm>

Q_LOGGING_CATEGORY(lcChat, "fjordmeet.chat", QtInfoMsg)

namespace {
const int PageSize = 100;            // messages per request (Talk allows up to 200)
const qint64 GroupSeconds = 5 * 60;  // messages closer than this from one writer are grouped
const QString MetaBeginning = QStringLiteral("beginning:");   // + token: id of the first message
const int PollSeconds = 30;          // the server answers within this, with 304 if nothing came
const int PollGuardMs = (PollSeconds + 15) * 1000;
const int RetryMs[] = { 2000, 5000, 15000, 30000 };   // after failed polls

qint64 number(const QJsonObject &object, const char *key)
{
    const QJsonValue value = object.value(QLatin1String(key));
    return value.isString() ? value.toString().toLongLong() : qint64(value.toDouble());
}

QString str(const QJsonObject &object, const char *key)
{
    return object.value(QLatin1String(key)).toString();
}

bool expired(const QJsonObject &message)
{
    const qint64 expires = number(message, "expirationTimestamp");
    return expires > 0 && expires < QDateTime::currentMSecsSinceEpoch() / 1000;
}
}

ChatModel::ChatModel(QObject *parent)
    : QAbstractListModel(parent)
{
    if (Account *account = Account::current())
        m_me = account->userId();
    m_pollTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &ChatModel::poll);
    m_pollGuard.setSingleShot(true);
    m_pollGuard.setInterval(PollGuardMs);
    connect(&m_pollGuard, &QTimer::timeout, this, [this]() {
        if (m_pollReply) {
            qCInfo(lcChat) << m_token << "poll: no answer in time, starting again";
            m_pollReply->abort();
        }
    });
    if (SyncEngine *sync = SyncEngine::instance()) {
        connect(sync, &SyncEngine::onlineChanged, this, [this, sync]() {
            // Back online: catch up at once rather than wait for the pause
            if (sync->online() && m_active && !m_token.isEmpty()) {
                m_failures = 0;
                stopPolling();
                refresh();
            }
        });
    }
}

ChatModel::~ChatModel()
{
    m_pollTimer.stop();
    // Abort without running the answer handlers on a model that is going away
    for (QNetworkReply *reply : { m_pollReply.data(), m_reply.data() }) {
        if (reply) {
            reply->disconnect(this);
            reply->abort();
        }
    }
}

void ChatModel::setActive(bool active)
{
    if (active == m_active)
        return;
    m_active = active;
    emit activeChanged();
    if (m_token.isEmpty() || m_testMessages > 0)
        return;
    if (active) {
        m_failures = 0;
        if (m_reply && !m_older)
            return;   // the newest messages are on their way; listening starts after
        if (m_refreshed.isValid() && m_refreshed.elapsed() < 10000)
            schedulePoll(0);   // just fetched (the page opened): listen at once
        else
            refresh();         // back in front: fetch what came meanwhile, then listen
    } else {
        stopPolling();
    }
}

void ChatModel::stopPolling()
{
    m_pollTimer.stop();
    m_pollGuard.stop();
    if (m_pollReply) {
        QNetworkReply *reply = m_pollReply;
        m_pollReply = nullptr;
        reply->abort();
        emit listeningChanged();
    }
}

void ChatModel::schedulePoll(int delayMs)
{
    if (!m_active || m_token.isEmpty() || m_testMessages > 0 || m_pollReply)
        return;
    if (delayMs <= 0)
        poll();
    else
        m_pollTimer.start(delayMs);
}

void ChatModel::readHeaders(QNetworkReply *reply)
{
    // Which of the user's messages everybody has read (servers with
    // chat-read-status, and only if the user shares read status)
    const QByteArray header = reply->rawHeader("X-Chat-Last-Common-Read");
    if (header.isEmpty())
        return;
    const qint64 lastCommonRead = header.toLongLong();
    if (lastCommonRead != m_lastCommonRead) {
        m_lastCommonRead = lastCommonRead;
        if (!m_rows.isEmpty())
            emit dataChanged(index(0), index(m_rows.size() - 1), { ReadStatusRole });
    }
}

void ChatModel::poll()
{
    Account *account = Account::current();
    if (!account || !account->loggedIn() || !m_active || m_pollReply)
        return;
    if (m_reply && !m_older) {
        // The newest messages are being fetched; listen when they are in
        return;
    }
    const qint64 newest = m_rows.isEmpty() ? 0 : m_rows.first().id;
    QString path = QStringLiteral("/ocs/v2.php/apps/spreed/api/v1/chat/%1?format=json&lookIntoFuture=1"
                                  "&timeout=%2&limit=%3&includeLastKnown=0&setReadMarker=1"
                                  "&markNotificationsAsRead=1")
            .arg(QString::fromLatin1(QUrl::toPercentEncoding(m_token))).arg(PollSeconds).arg(PageSize);
    if (newest > 0)
        path += QStringLiteral("&lastKnownMessageId=%1").arg(newest);
    m_pollReply = account->network()->get(account->apiRequest(path));
    m_pollGuard.start();
    emit listeningChanged();
    QNetworkReply *reply = m_pollReply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply != m_pollReply)
            return;   // stopped meanwhile
        m_pollReply = nullptr;
        m_pollGuard.stop();
        emit listeningChanged();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200 || status == 304) {
            m_failures = 0;
            setError(NoError, QString());
            readHeaders(reply);
            if (status == 200) {
                const QJsonArray messages = QJsonDocument::fromJson(reply->readAll()).object()
                        .value(QStringLiteral("ocs")).toObject().value(QStringLiteral("data")).toArray();
                Store::instance().saveMessages(m_token, messages);
                const int added = merge(messages, true);
                qCInfo(lcChat) << m_token << "poll: 200," << messages.size() << "messages," << added << "new";
            }
            schedulePoll(0);
            return;
        }
        if (status == 404 || status == 412 || status == 401) {
            // Gone, behind the lobby, or no longer allowed: stop listening
            qCInfo(lcChat) << m_token << "poll: stopped," << status;
            setError(ServerError, QString::number(status));
            return;
        }
        const int retry = RetryMs[qMin(m_failures, int(sizeof(RetryMs) / sizeof(RetryMs[0])) - 1)];
        ++m_failures;
        if (status == 0) {
            qCInfo(lcChat) << m_token << "poll: failed" << reply->errorString() << "; again in" << retry << "ms";
            // One dropped poll is normal on mobile networks; say offline after the second
            if (m_failures > 1)
                setError(NetworkError, reply->errorString());
        } else {
            qCInfo(lcChat) << m_token << "poll: failed" << status << "; again in" << retry << "ms";
            setError(ServerError, QString::number(status));
        }
        schedulePoll(retry);
    });
}

void ChatModel::setToken(const QString &token)
{
    if (token == m_token)
        return;
    m_token = token;
    emit tokenChanged();
    load();
    refresh();
}

void ChatModel::setTestMessages(int count)
{
    if (count == m_testMessages)
        return;
    m_testMessages = count;
    emit tokenChanged();
    fillTest();
}

void ChatModel::resetColors()
{
    for (const Row &row : m_rows)
        row.htmlReady = false;
    if (!m_rows.isEmpty())
        emit dataChanged(index(0), index(m_rows.size() - 1), { TextRole });
    emit colorsChanged();
}

void ChatModel::setLinkColor(const QString &color)
{
    if (color != m_colors.link) { m_colors.link = color; resetColors(); }
}

void ChatModel::setMentionColor(const QString &color)
{
    if (color != m_colors.mention) { m_colors.mention = color; resetColors(); }
}

void ChatModel::setSecondaryColor(const QString &color)
{
    if (color != m_colors.secondary) { m_colors.secondary = color; resetColors(); }
}

ChatModel::Row ChatModel::makeRow(const QJsonObject &message) const
{
    Row row;
    row.json = message;
    row.id = number(message, "id");
    row.timestamp = number(message, "timestamp");
    row.actorType = str(message, "actorType");
    row.actorId = str(message, "actorId");
    row.actorName = str(message, "actorDisplayName");
    row.system = !str(message, "systemMessage").isEmpty();
    row.deleted = str(message, "messageType") == QStringLiteral("comment_deleted");
    row.mine = row.actorType == QStringLiteral("users") && row.actorId == m_me;
    row.edited = number(message, "lastEditTimestamp") > 0;

    const QJsonObject reactions = message.value(QStringLiteral("reactions")).toObject();
    QVariantList self;
    for (const QJsonValue &value : message.value(QStringLiteral("reactionsSelf")).toArray())
        self << value.toString();
    QVector<QVariantMap> list;
    for (auto it = reactions.constBegin(); it != reactions.constEnd(); ++it) {
        QVariantMap reaction;
        reaction.insert(QStringLiteral("emoji"), it.key());
        reaction.insert(QStringLiteral("count"), it.value().toInt());
        reaction.insert(QStringLiteral("self"), self.contains(it.key()));
        list << reaction;
    }
    std::stable_sort(list.begin(), list.end(), [](const QVariantMap &a, const QVariantMap &b) {
        return a.value(QStringLiteral("count")).toInt() > b.value(QStringLiteral("count")).toInt();
    });
    for (const QVariantMap &reaction : list)
        row.reactions << reaction;

    const QJsonObject parent = message.value(QStringLiteral("parent")).toObject();
    if (!parent.isEmpty() && !row.system) {
        row.hasParent = true;
        row.parentActor = str(parent, "actorDisplayName");
        row.parentDeleted = str(parent, "messageType") == QStringLiteral("comment_deleted");
        if (!row.parentDeleted)
            row.parentText = Store::plainText(parent);
    }
    return row;
}

bool ChatModel::sameDay(qint64 a, qint64 b) const
{
    return QDateTime::fromMSecsSinceEpoch(a * 1000).date() == QDateTime::fromMSecsSinceEpoch(b * 1000).date();
}

int ChatModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant ChatModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();
    const int i = index.row();
    const Row &row = m_rows.at(i);
    // The message before this one (older): the next row
    const Row *before = i + 1 < m_rows.size() ? &m_rows.at(i + 1) : nullptr;
    switch (role) {
    case IdRole: return row.id;
    case ActorTypeRole: return row.actorType;
    case ActorIdRole: return row.actorId;
    case ActorNameRole: return row.actorName;
    case MineRole: return row.mine;
    case SystemRole: return row.system;
    case TextRole:
        if (!row.htmlReady) {
            row.html = row.deleted ? QString() : MessageFormat::styled(row.json, m_me, m_colors);
            row.htmlReady = true;
        }
        return row.html;
    case TimestampRole: return QDateTime::fromMSecsSinceEpoch(row.timestamp * 1000);
    case DayBreakRole: return !before || !sameDay(before->timestamp, row.timestamp);
    case GroupedRole:
        return before && !row.system && !before->system && !row.hasParent
                && before->actorType == row.actorType && before->actorId == row.actorId
                && row.timestamp - before->timestamp < GroupSeconds
                && sameDay(before->timestamp, row.timestamp);
    case DeletedRole: return row.deleted;
    case EditedRole: return row.edited;
    case ReactionsRole: return row.reactions;
    case HasParentRole: return row.hasParent;
    case ParentActorRole: return row.parentActor;
    case ParentTextRole: return row.parentText;
    case ParentDeletedRole: return row.parentDeleted;
    case ReadStatusRole:
        if (!row.mine || row.system || m_testMessages > 0)
            return 0;
        if (m_lastCommonRead <= 0)
            return 0;
        return row.id <= m_lastCommonRead ? 2 : 1;
    default: return QVariant();
    }
}

QHash<int, QByteArray> ChatModel::roleNames() const
{
    return {
        { IdRole, "messageId" },
        { ActorTypeRole, "actorType" },
        { ActorIdRole, "actorId" },
        { ActorNameRole, "actorName" },
        { MineRole, "mine" },
        { SystemRole, "system" },
        { TextRole, "text" },
        { TimestampRole, "timestamp" },
        { DayBreakRole, "dayBreak" },
        { GroupedRole, "grouped" },
        { DeletedRole, "deleted" },
        { EditedRole, "edited" },
        { ReactionsRole, "reactions" },
        { HasParentRole, "hasParent" },
        { ParentActorRole, "parentActor" },
        { ParentTextRole, "parentText" },
        { ParentDeletedRole, "parentDeleted" },
        { ReadStatusRole, "readStatus" },
    };
}

void ChatModel::load()
{
    beginResetModel();
    m_rows.clear();
    for (const QJsonObject &message : Store::instance().messages(m_token)) {
        if (!expired(message))
            m_rows << makeRow(message);
    }
    endResetModel();
    emit countChanged();
    const QString beginning = Store::instance().meta(MetaBeginning + m_token);
    setAtBeginning(!m_rows.isEmpty() && !beginning.isEmpty()
                   && beginning.toLongLong() >= m_rows.last().id);
    qCInfo(lcChat) << m_token << "stored:" << m_rows.size() << "messages";
}

int ChatModel::findRow(qint64 id) const
{
    const int pos = insertPosition(id);
    return pos < m_rows.size() && m_rows.at(pos).id == id ? pos : -1;
}

// Rows are sorted by id, newest (largest) first
int ChatModel::insertPosition(qint64 id) const
{
    auto it = std::lower_bound(m_rows.constBegin(), m_rows.constEnd(), id,
                               [](const Row &row, qint64 value) { return row.id > value; });
    return int(it - m_rows.constBegin());
}

void ChatModel::neighboursChanged(int row)
{
    // A row's day break and grouping depend on the row after it
    const QVector<int> roles = { DayBreakRole, GroupedRole };
    if (row - 1 >= 0 && row - 1 < m_rows.size())
        emit dataChanged(index(row - 1), index(row - 1), roles);
    if (row + 1 < m_rows.size())
        emit dataChanged(index(row + 1), index(row + 1), roles);
}

// Returns how many messages were added. countNew: they came at the bottom
// (polling), so the page is told before and after.
int ChatModel::merge(const QJsonArray &messages, bool countNew)
{
    const int before = m_rows.size();
    if (countNew)
        emit newestArriving();
    // Oldest first, so a block of older messages is appended in order
    QVector<QJsonObject> list;
    for (const QJsonValue &value : messages)
        list << value.toObject();
    std::sort(list.begin(), list.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return number(a, "id") < number(b, "id");
    });
    for (const QJsonObject &message : list) {
        if (Store::isHiddenSystemMessage(message)) {
            const QJsonObject parent = message.value(QStringLiteral("parent")).toObject();
            const int row = findRow(number(parent, "id"));
            if (row >= 0) {
                m_rows[row] = makeRow(parent);
                emit dataChanged(index(row), index(row));
            }
            continue;
        }
        if (expired(message))
            continue;
        const qint64 id = number(message, "id");
        const int existing = findRow(id);
        if (existing >= 0) {
            m_rows[existing] = makeRow(message);
            emit dataChanged(index(existing), index(existing));
            continue;
        }
        const int pos = insertPosition(id);
        beginInsertRows(QModelIndex(), pos, pos);
        m_rows.insert(pos, makeRow(message));
        endInsertRows();
        neighboursChanged(pos);
    }
    const int added = m_rows.size() - before;
    if (added != 0)
        emit countChanged();
    if (countNew)
        emit newestArrived(added);
    return added;
}

void ChatModel::setAtBeginning(bool value)
{
    if (value != m_atBeginning) {
        m_atBeginning = value;
        emit atBeginningChanged();
    }
}

void ChatModel::setError(Error error, const QString &detail)
{
    if (error != m_error || detail != m_errorDetail) {
        m_error = error;
        m_errorDetail = detail;
        emit errorChanged();
    }
}

void ChatModel::refresh()
{
    if (m_token.isEmpty() || m_testMessages > 0)
        return;
    request(false);
}

void ChatModel::fetchOlder()
{
    if (m_token.isEmpty() || m_testMessages > 0 || m_atBeginning || m_reply || m_rows.isEmpty())
        return;
    request(true);
}

void ChatModel::request(bool older)
{
    Account *account = Account::current();
    if (!account || !account->loggedIn())
        return;
    if (m_reply) {
        if (older)
            return;
        m_reply->abort();   // the newest messages matter more
    }
    QString path = QStringLiteral("/ocs/v2.php/apps/spreed/api/v1/chat/%1?format=json&lookIntoFuture=0&limit=%2")
            .arg(QString::fromLatin1(QUrl::toPercentEncoding(m_token))).arg(PageSize);
    if (older)
        path += QStringLiteral("&lastKnownMessageId=%1").arg(m_rows.last().id);
    m_older = older;
    m_reply = account->network()->get(account->apiRequest(path));
    emit loadingChanged();
    QNetworkReply *reply = m_reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, older]() {
        reply->deleteLater();
        if (reply != m_reply)
            return;   // replaced by a newer request
        m_reply = nullptr;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200) {
            const QByteArray body = reply->readAll();
            const QJsonArray messages = QJsonDocument::fromJson(body).object()
                    .value(QStringLiteral("ocs")).toObject().value(QStringLiteral("data")).toArray();
            qCInfo(lcChat) << m_token << (older ? "older" : "newest") << ": 200,"
                           << messages.size() << "messages," << body.size() << "bytes";
            setError(NoError, QString());
            if (!older && !messages.isEmpty() && !m_rows.isEmpty()) {
                // More new messages than one page: forget the stored ones
                // rather than keep a hole in the conversation
                qint64 oldestNew = 0;
                for (const QJsonValue &value : messages) {
                    const qint64 id = number(value.toObject(), "id");
                    if (oldestNew == 0 || id < oldestNew)
                        oldestNew = id;
                }
                if (messages.size() >= PageSize && oldestNew > m_rows.first().id) {
                    qCInfo(lcChat) << m_token << "gap after" << m_rows.first().id << ": starting afresh";
                    Store::instance().removeMessages(m_token);
                    Store::instance().setMeta(MetaBeginning + m_token, QString());
                    beginResetModel();
                    m_rows.clear();
                    endResetModel();
                    setAtBeginning(false);
                }
            }
            readHeaders(reply);
            Store::instance().saveMessages(m_token, messages);
            merge(messages, !older && !m_rows.isEmpty());
            if (messages.size() < PageSize && (older || m_rows.size() < PageSize)) {
                // Fewer than asked for: this is where the conversation starts
                if (!m_rows.isEmpty())
                    Store::instance().setMeta(MetaBeginning + m_token, QString::number(m_rows.last().id));
                setAtBeginning(true);
            }
        } else if (status == 304) {
            qCInfo(lcChat) << m_token << (older ? "older" : "newest") << ": 304 nothing more";
            setError(NoError, QString());
            readHeaders(reply);
            if (older || m_rows.isEmpty()) {
                if (!m_rows.isEmpty())
                    Store::instance().setMeta(MetaBeginning + m_token, QString::number(m_rows.last().id));
                setAtBeginning(true);
            }
        } else if (status == 0) {
            if (reply->error() != QNetworkReply::OperationCanceledError) {
                qCInfo(lcChat) << m_token << "failed" << reply->errorString();
                setError(NetworkError, reply->errorString());
            }
        } else {
            qCInfo(lcChat) << m_token << "failed" << status;
            setError(ServerError, QString::number(status));
        }
        emit loadingChanged();
        // After the newest messages: listen for what comes next
        if (!older) {
            if (status == 200 || status == 304) {
                m_refreshed.start();
                schedulePoll(0);
            }
            else if (status == 0 && reply->error() != QNetworkReply::OperationCanceledError)
                schedulePoll(RetryMs[qMin(m_failures++, 3)]);
        }
    });
}

// Made-up messages of every kind, oldest first in time, for measuring how
// smoothly a long chat scrolls. Nothing is stored or sent.
void ChatModel::fillTest()
{
    beginResetModel();
    m_rows.clear();
    const qint64 now = QDateTime::currentMSecsSinceEpoch() / 1000;
    const int count = m_testMessages;
    const QStringList people = { QStringLiteral("kari"), QStringLiteral("ola"), m_me.isEmpty() ? QStringLiteral("me") : m_me };
    const QStringList names = { QStringLiteral("Kari Nordmann"), QStringLiteral("Ola Berg"), QStringLiteral("Me") };
    const QStringList texts = {
        QStringLiteral("Ser dere klokka 10?"),
        QStringLiteral("Fint! Jeg tar en titt i kveld."),
        QStringLiteral("Her er **forslaget** til forsiden, se https://example.org/forside og si fra hva dere synes."),
        QStringLiteral("Husk:\n- kaffe\n- kake\n- `skissene`"),
        QStringLiteral("Det ble en lang dag. Vi gikk gjennom hele planen punkt for punkt, og det meste er på plass. Det som gjenstår er budsjettet og datoen for lanseringen, som vi tar på torsdag."),
        QStringLiteral("👍"),
        QStringLiteral("> Sitat fra møtet\nEnig i det."),
    };
    m_rows.reserve(count);
    for (int i = 0; i < count; ++i) {
        const int n = count - 1 - i;   // n: 0 is the oldest
        QJsonObject message;
        message.insert(QStringLiteral("id"), double(n + 1));
        message.insert(QStringLiteral("timestamp"), double(now - qint64(count - n) * 600));
        const int who = (n / 3) % 3;
        message.insert(QStringLiteral("actorType"), QStringLiteral("users"));
        message.insert(QStringLiteral("actorId"), people.at(who));
        message.insert(QStringLiteral("actorDisplayName"), names.at(who));
        message.insert(QStringLiteral("markdown"), true);
        QJsonObject params;
        if (n % 25 == 0) {
            message.insert(QStringLiteral("systemMessage"), QStringLiteral("user_added"));
            message.insert(QStringLiteral("message"), QStringLiteral("{actor} added {user}"));
            params.insert(QStringLiteral("actor"), QJsonObject{ { QStringLiteral("type"), QStringLiteral("user") }, { QStringLiteral("id"), QStringLiteral("kari") }, { QStringLiteral("name"), names.at(0) } });
            params.insert(QStringLiteral("user"), QJsonObject{ { QStringLiteral("type"), QStringLiteral("user") }, { QStringLiteral("id"), QStringLiteral("ola") }, { QStringLiteral("name"), names.at(1) } });
        } else if (n % 17 == 0) {
            message.insert(QStringLiteral("message"), QStringLiteral("{file}"));
            params.insert(QStringLiteral("file"), QJsonObject{ { QStringLiteral("type"), QStringLiteral("file") }, { QStringLiteral("name"), QStringLiteral("forside-%1.png").arg(n) }, { QStringLiteral("link"), QStringLiteral("https://example.org/f/%1").arg(n) } });
        } else if (n % 11 == 0) {
            message.insert(QStringLiteral("message"), QStringLiteral("{mention-user1} tar du med skissene?"));
            params.insert(QStringLiteral("mention-user1"), QJsonObject{ { QStringLiteral("type"), QStringLiteral("user") }, { QStringLiteral("id"), people.at(2) }, { QStringLiteral("name"), names.at(2) } });
        } else {
            message.insert(QStringLiteral("message"), texts.at(n % texts.size()));
        }
        message.insert(QStringLiteral("messageParameters"), params);
        if (n % 7 == 3) {
            message.insert(QStringLiteral("reactions"), QJsonObject{ { QStringLiteral("👍"), 3 }, { QStringLiteral("❤️"), 1 } });
            message.insert(QStringLiteral("reactionsSelf"), QJsonArray{ QStringLiteral("👍") });
        }
        if (n % 13 == 5 && n > 0) {
            message.insert(QStringLiteral("parent"), QJsonObject{
                { QStringLiteral("id"), double(n) }, { QStringLiteral("actorDisplayName"), names.at(1) },
                { QStringLiteral("message"), texts.at(1) }, { QStringLiteral("messageParameters"), QJsonObject() } });
        }
        if (n % 41 == 7)
            message.insert(QStringLiteral("lastEditTimestamp"), double(now));
        m_rows << makeRow(message);
    }
    endResetModel();
    emit countChanged();
    setAtBeginning(true);
}
