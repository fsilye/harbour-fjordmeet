// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "shareditemsmodel.h"
#include "ocs.h"
#include "sharedformat.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <algorithm>

SharedItemsModel::SharedItemsModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void SharedItemsModel::setToken(const QString &token)
{
    if (token == m_token)
        return;
    m_token = token;
    emit settingsChanged();
    refresh();
}

void SharedItemsModel::setObjectType(const QString &type)
{
    if (type == m_objectType)
        return;
    m_objectType = type;
    emit settingsChanged();
    refresh();
}

void SharedItemsModel::setLoading(bool loading, const QString &error)
{
    m_loading = loading;
    m_error = error;
    emit loadingChanged();
}

void SharedItemsModel::refresh()
{
    ++m_generation;
    beginResetModel();
    m_rows.clear();
    endResetModel();
    emit countChanged();
    m_atEnd = false;
    if (m_token.isEmpty()) {
        setLoading(false);
        return;
    }
    request(false);
}

void SharedItemsModel::fetchMore()
{
    if (m_loading || m_atEnd || m_objectType.isEmpty() || m_rows.isEmpty())
        return;
    request(true);
}

void SharedItemsModel::request(bool more)
{
    const int generation = m_generation;
    setLoading(true);
    const QString base = Ocs::spreed(QStringLiteral("v1/chat/") + Ocs::part(m_token));
    QVariantMap params;
    if (m_objectType.isEmpty()) {
        params.insert(QStringLiteral("limit"), OverviewLimit);
        Ocs::send(this, "GET", base + QStringLiteral("/share/overview"), params,
                  [this, generation](int status, const QJsonValue &data, const QString &detail) {
            if (generation != m_generation)
                return;
            if (!Ocs::ok(status)) {
                setLoading(false, detail);
                return;
            }
            // Talk's own order of the kinds
            static const QStringList order = {
                QStringLiteral("media"), QStringLiteral("file"), QStringLiteral("voice"),
                QStringLiteral("audio"), QStringLiteral("poll"), QStringLiteral("recording"),
                QStringLiteral("location"), QStringLiteral("deckcard"), QStringLiteral("other")
            };
            const QJsonObject overview = data.toObject();
            m_types.clear();
            m_counts.clear();
            for (const QString &kind : order) {
                const int n = overview.value(kind).toArray().size();
                if (n > 0) {
                    m_types << kind;
                    m_counts.insert(kind, n);
                }
            }
            for (auto it = overview.constBegin(); it != overview.constEnd(); ++it) {
                const int n = it.value().toArray().size();
                if (n > 0 && !order.contains(it.key())) {
                    m_types << it.key();
                    m_counts.insert(it.key(), n);
                }
            }
            emit typesChanged();
            m_atEnd = true;
            setLoading(false);
        });
        return;
    }
    params.insert(QStringLiteral("objectType"), m_objectType);
    params.insert(QStringLiteral("limit"), PageSize);
    if (more)
        params.insert(QStringLiteral("lastKnownMessageId"), m_rows.last().value(QStringLiteral("messageId")));
    Ocs::send(this, "GET", base + QStringLiteral("/share"), params,
              [this, generation](int status, const QJsonValue &data, const QString &detail) {
        if (generation != m_generation)
            return;
        if (!Ocs::ok(status)) {
            setLoading(false, detail);
            return;
        }
        // An object keyed by message id (an empty array when there is nothing)
        QVector<QVariantMap> items;
        const QJsonObject messages = data.toObject();
        for (auto it = messages.constBegin(); it != messages.constEnd(); ++it)
            items << SharedFormat::item(it.value().toObject());
        const QJsonArray list = data.toArray();
        for (const QJsonValue &value : list)
            items << SharedFormat::item(value.toObject());
        std::sort(items.begin(), items.end(), [](const QVariantMap &a, const QVariantMap &b) {
            return a.value(QStringLiteral("messageId")).toLongLong() > b.value(QStringLiteral("messageId")).toLongLong();
        });
        if (items.size() < PageSize)
            m_atEnd = true;
        if (!items.isEmpty()) {
            beginInsertRows(QModelIndex(), m_rows.size(), m_rows.size() + items.size() - 1);
            m_rows += items;
            endInsertRows();
            emit countChanged();
        }
        setLoading(false);
    });
}

int SharedItemsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant SharedItemsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();
    const QVariantMap &row = m_rows.at(index.row());
    switch (role) {
    case MessageIdRole: return row.value(QStringLiteral("messageId"));
    case ActorNameRole: return row.value(QStringLiteral("actorName"));
    case TimestampRole: return QDateTime::fromMSecsSinceEpoch(row.value(QStringLiteral("timestamp")).toLongLong() * 1000);
    case TextRole: return row.value(QStringLiteral("text"));
    case KindRole: return row.value(QStringLiteral("kind"));
    case NameRole: return row.value(QStringLiteral("name"));
    case LinkRole: return row.value(QStringLiteral("link"));
    case PollIdRole: return row.value(QStringLiteral("pollId"));
    case FileRole: return row.value(QStringLiteral("file"));
    default: return QVariant();
    }
}

QHash<int, QByteArray> SharedItemsModel::roleNames() const
{
    return {
        { MessageIdRole, "messageId" },
        { ActorNameRole, "actorName" },
        { TimestampRole, "timestamp" },
        { TextRole, "text" },
        { KindRole, "kind" },
        { NameRole, "name" },
        { LinkRole, "link" },
        { PollIdRole, "pollId" },
        { FileRole, "file" },
    };
}
