// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "conversationsmodel.h"
#include "syncengine.h"

#include <QDateTime>

ConversationsModel::ConversationsModel(SyncEngine *sync, QObject *parent)
    : QAbstractListModel(parent)
{
    connect(sync, &SyncEngine::conversationsChanged, this, &ConversationsModel::reload);
    connect(sync, &SyncEngine::storeReset, this, &ConversationsModel::reload);
    reload();
}

void ConversationsModel::reload()
{
    m_all.clear();
    for (const Store::Conversation &c : Store::instance().conversations()) {
        if (!c.archived)
            m_all << c;
    }
    applyFilter();
}

void ConversationsModel::setFilter(const QString &filter)
{
    const QString trimmed = filter.trimmed();
    if (trimmed == m_filter)
        return;
    m_filter = trimmed;
    emit filterChanged();
    applyFilter();
}

void ConversationsModel::applyFilter()
{
    beginResetModel();
    m_shown.clear();
    for (const Store::Conversation &c : m_all) {
        if (m_filter.isEmpty() || c.displayName.contains(m_filter, Qt::CaseInsensitive))
            m_shown << c;
    }
    endResetModel();
    emit countChanged();
}

int ConversationsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_shown.size();
}

QVariant ConversationsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_shown.size())
        return QVariant();
    const Store::Conversation &c = m_shown.at(index.row());
    switch (role) {
    case TokenRole: return c.token;
    case TypeRole: return c.type;
    case NameRole: return c.name;
    case DisplayNameRole: return c.displayName;
    case UnreadRole: return c.unread;
    case MentionRole: return c.unreadMention;
    case MentionDirectRole: return c.unreadMentionDirect;
    case FavoriteRole: return c.favorite;
    case HasCallRole: return c.hasCall;
    case ReadOnlyRole: return c.readOnly;
    case LastActivityRole:
        return c.lastActivity > 0 ? QDateTime::fromMSecsSinceEpoch(c.lastActivity * 1000) : QDateTime();
    case LastActorRole: return c.lastActor;
    case LastActorIsMeRole: return c.lastActorIsMe;
    case LastTextRole: return c.lastText;
    case LastDeletedRole: return c.lastDeleted;
    case AvatarVersionRole: return c.avatarVersion;
    case StatusRole: return c.status;
    case SectionRole: return c.favorite ? QStringLiteral("favorites") : QStringLiteral("conversations");
    default: return QVariant();
    }
}

QHash<int, QByteArray> ConversationsModel::roleNames() const
{
    return {
        { TokenRole, "token" },
        { TypeRole, "type" },
        { NameRole, "name" },
        { DisplayNameRole, "displayName" },
        { UnreadRole, "unread" },
        { MentionRole, "mention" },
        { MentionDirectRole, "mentionDirect" },
        { FavoriteRole, "favorite" },
        { HasCallRole, "hasCall" },
        { ReadOnlyRole, "readOnly" },
        { LastActivityRole, "lastActivity" },
        { LastActorRole, "lastActor" },
        { LastActorIsMeRole, "lastActorIsMe" },
        { LastTextRole, "lastText" },
        { LastDeletedRole, "lastDeleted" },
        { AvatarVersionRole, "avatarVersion" },
        { StatusRole, "status" },
        { SectionRole, "section" },
    };
}
