// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "openconversationsmodel.h"
#include "ocs.h"

#include <QJsonArray>

OpenConversationsModel::OpenConversationsModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_delay.setSingleShot(true);
    m_delay.setInterval(300);
    connect(&m_delay, &QTimer::timeout, this, &OpenConversationsModel::refresh);
    m_delay.start();
}

void OpenConversationsModel::setSearch(const QString &search)
{
    if (search == m_search)
        return;
    m_search = search;
    emit searchChanged();
    m_delay.start();
}

void OpenConversationsModel::refresh()
{
    m_delay.stop();
    const int generation = ++m_generation;
    m_loading = true;
    emit loadingChanged();
    Ocs::send(this, "GET", Ocs::spreed(QStringLiteral("v4/listed-room")),
              { { QStringLiteral("searchTerm"), m_search.trimmed() } },
              [this, generation](int status, const QJsonValue &data, const QString &detail) {
        if (generation != m_generation)
            return;
        m_loading = false;
        m_error = Ocs::ok(status) ? QString() : detail;
        QVector<QJsonObject> rows;
        for (const QJsonValue &value : data.toArray())
            rows << value.toObject();
        beginResetModel();
        m_rows = rows;
        endResetModel();
        emit countChanged();
        emit loadingChanged();
    });
}

int OpenConversationsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant OpenConversationsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();
    const QJsonObject &r = m_rows.at(index.row());
    switch (role) {
    case TokenRole: return r.value(QStringLiteral("token")).toString();
    case DisplayNameRole: return r.value(QStringLiteral("displayName")).toString();
    case DescriptionRole: return r.value(QStringLiteral("description")).toString();
    case TypeRole: return r.value(QStringLiteral("type")).toInt();
    case NameRole: return r.value(QStringLiteral("name")).toString();
    case AvatarVersionRole: return r.value(QStringLiteral("avatarVersion")).toString();
    }
    return QVariant();
}

QHash<int, QByteArray> OpenConversationsModel::roleNames() const
{
    return {
        { TokenRole, "token" },
        { DisplayNameRole, "displayName" },
        { DescriptionRole, "description" },
        { TypeRole, "type" },
        { NameRole, "name" },
        { AvatarVersionRole, "avatarVersion" },
    };
}
