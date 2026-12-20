// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chatmodel.h"
#include "account.h"
#include "store.h"
#include "syncengine.h"
#include "outbox.h"

#include <QBuffer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrl>
#include <algorithm>

Q_LOGGING_CATEGORY(lcChat, "fjordmeet.chat", QtInfoMsg)

namespace {
const int PageSize = 100;            // messages per request (Talk allows up to 200)
const qint64 GroupSeconds = 5 * 60;  // messages closer than this from one writer are grouped
const int MaxSeekPages = 30;         // showMessage() pages back at most 3000 messages
const QString MetaBeginning = QStringLiteral("beginning:");   // + token: id of the first message
const int PollSeconds = 30;          // the server answers within this, with 304 if nothing came
const int PollGuardMs = (PollSeconds + 15) * 1000;
const int RetryMs[] = { 2000, 5000, 15000, 30000 };   // after failed polls
// Messages in the outbox sort after every real one (ids are below 2^52)
const qint64 PendingBase = qint64(1) << 52;

QString tokenPath(const QString &token)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(token));
}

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
    if (Outbox *outbox = Outbox::instance()) {
        connect(outbox, &Outbox::queued, this, [this](const QString &token, const QString &referenceId) {
            if (token != m_token)
                return;
            for (const Store::Outgoing &m : Store::instance().outbox(token)) {
                if (m.referenceId != referenceId)
                    continue;
                removePending(referenceId);   // a retry: shown again as waiting
                const Row row = pendingRow(m);
                const int pos = insertPosition(row.id);
                beginInsertRows(QModelIndex(), pos, pos);
                m_rows.insert(pos, row);
                endInsertRows();
                neighboursChanged(pos);
                emit countChanged();
            }
        });
        connect(outbox, &Outbox::sent, this, [this](const QString &token, const QString &referenceId,
                                                    const QJsonObject &message) {
            if (token != m_token)
                return;
            removePending(referenceId);
            if (!message.isEmpty())
                merge(QJsonArray{ message }, true);
        });
        connect(outbox, &Outbox::failed, this, [this](const QString &token, const QString &referenceId) {
            if (token != m_token)
                return;
            for (int i = 0; i < m_rows.size(); ++i) {
                if (m_rows.at(i).referenceId == referenceId && m_rows.at(i).pending) {
                    m_rows[i].pending = 2;
                    emit dataChanged(index(i), index(i), { PendingRole });
                }
            }
        });
        connect(outbox, &Outbox::discarded, this, [this](const QString &token, const QString &referenceId) {
            if (token == m_token)
                removePending(referenceId);
        });
    }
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
    const qint64 newest = newestId();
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
    row.referenceId = str(message, "referenceId");
    const QJsonObject parameters = message.value(QStringLiteral("messageParameters")).toObject();
    for (auto it = parameters.constBegin(); it != parameters.constEnd(); ++it) {
        const QJsonObject p = it.value().toObject();
        if (str(p, "type") == QStringLiteral("talk-poll") && row.poll.isEmpty()) {
            row.poll.insert(QStringLiteral("id"), p.value(QStringLiteral("id")).toVariant().toInt());
            row.poll.insert(QStringLiteral("name"), str(p, "name"));
            continue;
        }
        if (str(p, "type") != QStringLiteral("file"))
            continue;
        row.hasFile = true;
        if (row.file.isEmpty()) {
            // Talk sends some of these as strings
            const auto value = [&p](const char *key) { return p.value(QLatin1String(key)).toVariant(); };
            row.file.insert(QStringLiteral("id"), value("id").toString());
            row.file.insert(QStringLiteral("name"), str(p, "name"));
            row.file.insert(QStringLiteral("path"), str(p, "path"));
            row.file.insert(QStringLiteral("mime"), str(p, "mimetype"));
            row.file.insert(QStringLiteral("size"), value("size").toLongLong());
            row.file.insert(QStringLiteral("preview"), str(p, "preview-available") == QStringLiteral("yes"));
            row.file.insert(QStringLiteral("width"), value("width").toInt());
            row.file.insert(QStringLiteral("height"), value("height").toInt());
            row.file.insert(QStringLiteral("link"), str(p, "link"));
            row.fileOnly = str(message, "message").trimmed() == QLatin1Char('{') + it.key() + QLatin1Char('}');
        }
    }
    row.voice = row.hasFile && str(message, "messageType") == QStringLiteral("voice-message");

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
    case PendingRole: return row.pending;
    case ReferenceIdRole: return row.referenceId;
    case HasFileRole: return row.hasFile;
    case FileRole: return row.file;
    case VoiceRole: return row.voice;
    case FileOnlyRole: return row.fileOnly;
    case PollRole: return row.poll;
    case ReadStatusRole:
        if (!row.mine || row.system || row.pending || m_testMessages > 0)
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
        { PendingRole, "pending" },
        { ReferenceIdRole, "referenceId" },
        { HasFileRole, "hasFile" },
        { FileRole, "file" },
        { VoiceRole, "voice" },
        { FileOnlyRole, "fileOnly" },
        { PollRole, "poll" },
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
    // Messages still in the outbox, at the bottom
    for (const Store::Outgoing &m : Store::instance().outbox(m_token))
        m_rows.insert(0, pendingRow(m));
    endResetModel();
    emit countChanged();
    const QString beginning = Store::instance().meta(MetaBeginning + m_token);
    setAtBeginning(!m_rows.isEmpty() && !beginning.isEmpty()
                   && beginning.toLongLong() >= m_rows.last().id);
    qCInfo(lcChat) << m_token << "stored:" << m_rows.size() << "messages";
}

// The newest message the server has (not one waiting in the outbox)
qint64 ChatModel::newestId() const
{
    for (const Row &row : m_rows) {
        if (!row.pending)
            return row.id;
    }
    return 0;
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
        // The user's own message, arrived by polling before the outbox heard back
        const QString referenceId = str(message, "referenceId");
        if (!referenceId.isEmpty())
            removePending(referenceId);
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
    if (m_token.isEmpty() || m_testMessages > 0 || m_atBeginning || m_reply || newestId() == 0)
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
                if (messages.size() >= PageSize && newestId() > 0 && oldestNew > newestId()) {
                    qCInfo(lcChat) << m_token << "gap after" << newestId() << ": starting afresh";
                    Store::instance().removeMessages(m_token);
                    Store::instance().setMeta(MetaBeginning + m_token, QString());
                    beginResetModel();
                    m_rows.clear();
                    for (const Store::Outgoing &m : Store::instance().outbox(m_token))
                        m_rows.insert(0, pendingRow(m));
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
        if (m_seeking > 0)
            QTimer::singleShot(0, this, [this]() { continueSeek(); });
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

ChatModel::Row ChatModel::pendingRow(const Store::Outgoing &m)
{
    QJsonObject message;
    message.insert(QStringLiteral("message"), m.text);
    message.insert(QStringLiteral("messageParameters"), QJsonObject());
    message.insert(QStringLiteral("markdown"), Account::current() && Account::current()->hasFeature(QStringLiteral("markdown-messages")));
    message.insert(QStringLiteral("actorType"), QStringLiteral("users"));
    message.insert(QStringLiteral("actorId"), m_me);
    message.insert(QStringLiteral("timestamp"), double(m.created / 1000));
    message.insert(QStringLiteral("referenceId"), m.referenceId);
    if (m.replyTo > 0) {
        message.insert(QStringLiteral("parent"), QJsonObject{
            { QStringLiteral("id"), double(m.replyTo) },
            { QStringLiteral("actorDisplayName"), m.parentActor },
            { QStringLiteral("message"), m.parentText },
            { QStringLiteral("messageParameters"), QJsonObject() } });
    }
    Row row = makeRow(message);
    row.mine = true;
    row.id = PendingBase + (m.created % (qint64(1) << 44)) * 16 + (m_pendingSeq++ % 16);
    row.pending = m.failed ? 2 : 1;
    return row;
}

void ChatModel::removePending(const QString &referenceId)
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).pending && m_rows.at(i).referenceId == referenceId) {
            beginRemoveRows(QModelIndex(), i, i);
            m_rows.removeAt(i);
            endRemoveRows();
            neighboursChanged(i - 1);
            emit countChanged();
            return;
        }
    }
}

void ChatModel::send(const QString &text, qint64 replyTo)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || m_token.isEmpty() || !Outbox::instance())
        return;
    QString parentActor;
    QString parentText;
    const int parent = replyTo > 0 ? findRow(replyTo) : -1;
    if (parent >= 0) {
        parentActor = m_rows.at(parent).actorName;
        parentText = Store::plainText(m_rows.at(parent).json);
    }
    Outbox::instance()->send(m_token, trimmed, replyTo, parentActor, parentText);
}

void ChatModel::retry(const QString &referenceId)
{
    if (Outbox::instance())
        Outbox::instance()->retry(referenceId);
}

void ChatModel::discard(const QString &referenceId)
{
    if (Outbox::instance())
        Outbox::instance()->discard(referenceId);
}

void ChatModel::updateRow(int row, const QJsonObject &message)
{
    m_rows[row] = makeRow(message);
    emit dataChanged(index(row), index(row));
    Store::instance().saveMessages(m_token, QJsonArray{ message });
}

// A request that changes something on the server; done gets ocs.data
void ChatModel::action(const QString &name, const QByteArray &verb, const QString &path,
                       const QByteArray &body, std::function<void(const QJsonValue &)> done)
{
    Account *account = Account::current();
    if (!account || !account->loggedIn())
        return;
    QNetworkRequest request = account->apiRequest(path);
    QNetworkReply *reply;
    if (body.isEmpty()) {
        reply = account->network()->sendCustomRequest(request, verb);
    } else {
        // Qt 5.6 takes a body for custom verbs only as a device
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
        QBuffer *buffer = new QBuffer;
        buffer->setData(body);
        buffer->open(QIODevice::ReadOnly);
        reply = account->network()->sendCustomRequest(request, verb, buffer);
        buffer->setParent(reply);
    }
    QPointer<ChatModel> self(this);
    connect(reply, &QNetworkReply::finished, this, [self, reply, name, done]() {
        reply->deleteLater();
        if (!self)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 200 && status < 300) {
            done(QJsonDocument::fromJson(reply->readAll()).object()
                 .value(QStringLiteral("ocs")).toObject().value(QStringLiteral("data")));
        } else {
            qCInfo(lcChat) << self->m_token << name << "failed" << status << reply->errorString();
            emit self->actionFailed(name, status == 0 ? reply->errorString() : QString::number(status));
        }
    });
}

void ChatModel::editMessage(qint64 id, const QString &text)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || findRow(id) < 0)
        return;
    action(QStringLiteral("edit"), "PUT",
           QStringLiteral("/ocs/v2.php/apps/spreed/api/v1/chat/%1/%2?format=json").arg(tokenPath(m_token)).arg(id),
           "message=" + QUrl::toPercentEncoding(trimmed), [this](const QJsonValue &data) {
        // The answer is the "message edited" system message; its parent is the message as it is now
        const QJsonArray messages{ data.toObject() };
        Store::instance().saveMessages(m_token, messages);
        merge(messages, false);
    });
}

void ChatModel::deleteMessage(qint64 id)
{
    if (findRow(id) < 0)
        return;
    action(QStringLiteral("delete"), "DELETE",
           QStringLiteral("/ocs/v2.php/apps/spreed/api/v1/chat/%1/%2?format=json").arg(tokenPath(m_token)).arg(id),
           QByteArray(), [this](const QJsonValue &data) {
        const QJsonArray messages{ data.toObject() };
        Store::instance().saveMessages(m_token, messages);
        merge(messages, false);
    });
}

void ChatModel::toggleReaction(qint64 id, const QString &emoji)
{
    const int row = findRow(id);
    if (row < 0 || emoji.isEmpty() || m_rows.at(row).pending)
        return;
    bool mine = false;
    for (const QJsonValue &value : m_rows.at(row).json.value(QStringLiteral("reactionsSelf")).toArray())
        mine = mine || value.toString() == emoji;
    const QString path = QStringLiteral("/ocs/v2.php/apps/spreed/api/v1/reaction/%1/%2?format=json")
            .arg(tokenPath(m_token)).arg(id);
    const QByteArray encoded = QUrl::toPercentEncoding(emoji);
    auto done = [this, id](const QJsonValue &data) {
        // The answer: every reaction with who gave it
        const int row = findRow(id);
        if (row < 0)
            return;
        QJsonObject message = m_rows.at(row).json;
        QJsonObject counts;
        QJsonArray self;
        const QJsonObject reactions = data.toObject();
        for (auto it = reactions.constBegin(); it != reactions.constEnd(); ++it) {
            const QJsonArray actors = it.value().toArray();
            counts.insert(it.key(), actors.size());
            for (const QJsonValue &actor : actors) {
                const QJsonObject a = actor.toObject();
                if (a.value(QStringLiteral("actorType")).toString() == QStringLiteral("users")
                        && a.value(QStringLiteral("actorId")).toString() == m_me)
                    self << it.key();
            }
        }
        message.insert(QStringLiteral("reactions"), counts);
        message.insert(QStringLiteral("reactionsSelf"), self);
        updateRow(row, message);
    };
    if (mine)
        action(QStringLiteral("reaction"), "DELETE", path + QStringLiteral("&reaction=") + QString::fromLatin1(encoded),
               QByteArray(), done);
    else
        action(QStringLiteral("reaction"), "POST", path, "reaction=" + encoded, done);
}

void ChatModel::markUnread(qint64 id)
{
    const int row = findRow(id);
    if (row < 0)
        return;
    // Read up to the message before this one
    qint64 before = 0;
    for (int i = row + 1; i < m_rows.size(); ++i) {
        if (!m_rows.at(i).pending) {
            before = m_rows.at(i).id;
            break;
        }
    }
    // Stop listening first: new messages would mark it read again
    stopPolling();
    action(QStringLiteral("unread"), "POST",
           QStringLiteral("/ocs/v2.php/apps/spreed/api/v1/chat/%1/read?format=json").arg(tokenPath(m_token)),
           "lastReadMessage=" + QByteArray::number(before), [this](const QJsonValue &) {
        emit markedUnread();
    });
}

QString ChatModel::plainText(qint64 id) const
{
    const int row = findRow(id);
    return row < 0 ? QString() : Store::plainText(m_rows.at(row).json);
}

QString ChatModel::actorName(qint64 id) const
{
    const int row = findRow(id);
    return row < 0 ? QString() : m_rows.at(row).actorName;
}

QString ChatModel::editableText(qint64 id) const
{
    const int row = findRow(id);
    if (row < 0)
        return QString();
    const QJsonObject &message = m_rows.at(row).json;
    QString text = str(message, "message");
    const QJsonObject parameters = message.value(QStringLiteral("messageParameters")).toObject();
    for (auto it = parameters.constBegin(); it != parameters.constEnd(); ++it) {
        const QJsonObject p = it.value().toObject();
        QString replacement = str(p, "name");
        if (it.key().startsWith(QStringLiteral("mention"))) {
            // How Talk reads a mention: @id, or @"id" when it has other characters
            QString id = str(p, "mention-id");
            if (id.isEmpty())
                id = str(p, "type") == QStringLiteral("call") ? QStringLiteral("all") : str(p, "id");
            static const QRegularExpression simple(QStringLiteral("^[A-Za-z0-9_.@'-]+$"));
            replacement = simple.match(id).hasMatch() ? QLatin1Char('@') + id
                                                      : QStringLiteral("@\"") + id + QLatin1Char('"');
        }
        text.replace(QLatin1Char('{') + it.key() + QLatin1Char('}'), replacement);
    }
    return text;
}

QString ChatModel::forwardText(qint64 id) const
{
    const int row = findRow(id);
    if (row < 0 || m_rows.at(row).fileOnly)
        return QString();   // a file alone goes as the file itself
    const QJsonObject &message = m_rows.at(row).json;
    QString text = str(message, "message");
    const QJsonObject parameters = message.value(QStringLiteral("messageParameters")).toObject();
    for (auto it = parameters.constBegin(); it != parameters.constEnd(); ++it) {
        const QJsonObject p = it.value().toObject();
        QString replacement = str(p, "name");
        // A forwarded mention names the person without calling them
        if (it.key().startsWith(QStringLiteral("mention")))
            replacement = QLatin1Char('@') + replacement;
        text.replace(QLatin1Char('{') + it.key() + QLatin1Char('}'), replacement);
    }
    return text.trimmed();
}

QString ChatModel::filePath(qint64 id) const
{
    const int row = findRow(id);
    return row < 0 ? QString() : m_rows.at(row).file.value(QStringLiteral("path")).toString();
}

void ChatModel::showMessage(qint64 id)
{
    if (id <= 0)
        return;
    m_seeking = id;
    m_seekPages = 0;
    continueSeek();
}

void ChatModel::continueSeek()
{
    if (m_seeking <= 0)
        return;
    const int row = findRow(m_seeking);
    if (row >= 0) {
        m_seeking = 0;
        emit messageShown(row);
        return;
    }
    if (m_atBeginning || m_testMessages > 0 || m_seekPages >= MaxSeekPages || m_error != NoError
            || m_rows.isEmpty() || (m_rows.last().id < m_seeking && newestId() >= m_seeking)) {
        // Not here (hidden, deleted or expired), or the network failed
        qCInfo(lcChat) << m_token << "message" << m_seeking << "not found";
        m_seeking = 0;
        emit messageNotFound();
        return;
    }
    if (m_reply)
        return;   // continues when this request is done
    ++m_seekPages;
    request(true);
    if (!m_reply) {
        // Not logged in: nothing will come
        m_seeking = 0;
        emit messageNotFound();
    }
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
            // A picture, a document or a voice message, in turn
            const int kind = (n / 17) % 3;
            const QString name = kind == 0 ? QStringLiteral("forside-%1.png").arg(n)
                               : kind == 1 ? QStringLiteral("Budsjett %1.pdf").arg(n)
                                           : QStringLiteral("Talk recording %1.ogg").arg(n);
            message.insert(QStringLiteral("message"), QStringLiteral("{file}"));
            if (kind == 2)
                message.insert(QStringLiteral("messageType"), QStringLiteral("voice-message"));
            params.insert(QStringLiteral("file"), QJsonObject{
                { QStringLiteral("type"), QStringLiteral("file") },
                { QStringLiteral("id"), QString::number(1000 + n) },
                { QStringLiteral("name"), name },
                { QStringLiteral("path"), QStringLiteral("Talk/") + name },
                { QStringLiteral("mimetype"), kind == 0 ? QStringLiteral("image/png") : kind == 1 ? QStringLiteral("application/pdf") : QStringLiteral("audio/ogg") },
                { QStringLiteral("size"), QString::number(48213 + n * 1000) },
                { QStringLiteral("preview-available"), kind == 0 ? QStringLiteral("yes") : QStringLiteral("no") },
                { QStringLiteral("width"), QStringLiteral("1200") },
                { QStringLiteral("height"), QStringLiteral("800") },
                { QStringLiteral("link"), QStringLiteral("https://example.org/f/%1").arg(n) } });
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
