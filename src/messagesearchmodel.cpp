// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "messagesearchmodel.h"
#include "ocs.h"
#include "sharedformat.h"
#include "store.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QSet>
#include <algorithm>

Q_LOGGING_CATEGORY(lcSearch, "fjordmeet.search", QtInfoMsg)

MessageSearchModel::MessageSearchModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_delay.setSingleShot(true);
    m_delay.setInterval(400);
    connect(&m_delay, &QTimer::timeout, this, &MessageSearchModel::search);
}

void MessageSearchModel::setToken(const QString &token)
{
    if (token == m_token)
        return;
    m_token = token;
    emit settingsChanged();
    m_delay.start();
}

void MessageSearchModel::setTerm(const QString &term)
{
    if (term == m_term)
        return;
    m_term = term;
    emit settingsChanged();
    m_delay.start();
}

void MessageSearchModel::search()
{
    ++m_generation;
    beginResetModel();
    m_rows.clear();
    endResetModel();
    emit countChanged();
    m_cursor.clear();
    m_serverError.clear();
    m_loading = false;
    emit loadingChanged();
    if (m_token.isEmpty() || m_term.trimmed().size() < 2)
        return;
    searchLocal();
    searchServer(QString());
}

void MessageSearchModel::searchLocal()
{
    QVector<QVariantMap> found;
    for (const QJsonObject &message : Store::instance().messages(m_token)) {
        if (!message.value(QStringLiteral("systemMessage")).toString().isEmpty())
            continue;
        if (message.value(QStringLiteral("messageType")).toString() == QStringLiteral("comment_deleted"))
            continue;
        const QString text = Store::plainText(message);
        if (!SharedFormat::matches(text, m_term))
            continue;
        QVariantMap item;
        item.insert(QStringLiteral("messageId"), message.value(QStringLiteral("id")).toVariant().toLongLong());
        item.insert(QStringLiteral("actorName"), message.value(QStringLiteral("actorDisplayName")).toString());
        item.insert(QStringLiteral("text"), text);
        item.insert(QStringLiteral("timestamp"), message.value(QStringLiteral("timestamp")).toVariant().toLongLong());
        found << item;
    }
    add(found);
}

void MessageSearchModel::searchServer(const QString &cursor)
{
    const int generation = m_generation;
    QVariantMap params;
    params.insert(QStringLiteral("term"), m_term.trimmed());
    params.insert(QStringLiteral("from"), QStringLiteral("/call/") + m_token);
    params.insert(QStringLiteral("limit"), PageSize);
    if (!cursor.isEmpty())
        params.insert(QStringLiteral("cursor"), cursor);
    m_loading = true;
    emit loadingChanged();
    Ocs::send(this, "GET", QStringLiteral("/ocs/v2.php/search/providers/talk-message-current/search"), params,
              [this, generation](int status, const QJsonValue &data, const QString &detail) {
        if (generation != m_generation)
            return;
        m_loading = false;
        if (!Ocs::ok(status)) {
            qCInfo(lcSearch) << "server search failed" << detail;
            m_serverError = detail;
            m_cursor.clear();
            emit loadingChanged();
            return;
        }
        const QJsonObject result = data.toObject();
        const QJsonArray entries = result.value(QStringLiteral("entries")).toArray();
        QVector<QVariantMap> found;
        for (const QJsonValue &value : entries) {
            const QVariantMap item = SharedFormat::searchEntry(value.toObject());
            const QString token = item.value(QStringLiteral("token")).toString();
            if (item.value(QStringLiteral("messageId")).toLongLong() > 0 && (token.isEmpty() || token == m_token))
                found << item;
        }
        const bool paginated = result.value(QStringLiteral("isPaginated")).toBool();
        m_cursor = paginated && entries.size() >= PageSize
                ? result.value(QStringLiteral("cursor")).toVariant().toString() : QString();
        add(found);
        emit loadingChanged();
    });
}

void MessageSearchModel::fetchMoreFromServer()
{
    if (!m_cursor.isEmpty() && !m_loading)
        searchServer(m_cursor);
}

void MessageSearchModel::add(const QVector<QVariantMap> &items)
{
    if (items.isEmpty())
        return;
    QSet<qint64> known;
    for (const QVariantMap &row : m_rows)
        known.insert(row.value(QStringLiteral("messageId")).toLongLong());
    QVector<QVariantMap> rows = m_rows;
    for (const QVariantMap &item : items) {
        const qint64 id = item.value(QStringLiteral("messageId")).toLongLong();
        if (!known.contains(id)) {
            known.insert(id);
            rows << item;
        }
    }
    if (rows.size() == m_rows.size())
        return;
    std::sort(rows.begin(), rows.end(), [](const QVariantMap &a, const QVariantMap &b) {
        return a.value(QStringLiteral("messageId")).toLongLong() > b.value(QStringLiteral("messageId")).toLongLong();
    });
    beginResetModel();
    m_rows = rows;
    endResetModel();
    emit countChanged();
}

int MessageSearchModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant MessageSearchModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();
    const QVariantMap &row = m_rows.at(index.row());
    switch (role) {
    case MessageIdRole: return row.value(QStringLiteral("messageId"));
    case ActorNameRole: return row.value(QStringLiteral("actorName"));
    case TextRole: return row.value(QStringLiteral("text"));
    case TimestampRole: return QDateTime::fromMSecsSinceEpoch(row.value(QStringLiteral("timestamp")).toLongLong() * 1000);
    default: return QVariant();
    }
}

QHash<int, QByteArray> MessageSearchModel::roleNames() const
{
    return {
        { MessageIdRole, "messageId" },
        { ActorNameRole, "actorName" },
        { TextRole, "text" },
        { TimestampRole, "timestamp" },
    };
}
