// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "conversationsmodel.h"
#include "syncengine.h"

#include <QDateTime>
#include <algorithm>

ConversationsModel::ConversationsModel(SyncEngine *sync, QObject *parent)
    : QAbstractListModel(parent)
{
    connect(sync, &SyncEngine::conversationsChanged, this, &ConversationsModel::reload);
    connect(sync, &SyncEngine::storeReset, this, &ConversationsModel::reload);
    reload();
}

void ConversationsModel::reload()
{
    m_every = Store::instance().conversations();
    m_all.clear();
    m_archivedCount = 0;
    for (const Store::Conversation &c : m_every) {
        m_archivedCount += c.archived ? 1 : 0;
        if (c.archived == m_showArchived)
            m_all << c;
    }
    applyFilter();
    emit unreadChanged();
}

int ConversationsModel::unreadConversations() const
{
    int n = 0;
    for (const Store::Conversation &c : m_every)
        n += c.unread > 0 && !c.archived ? 1 : 0;
    return n;
}

int ConversationsModel::unreadMessages() const
{
    int n = 0;
    for (const Store::Conversation &c : m_every)
        n += c.archived ? 0 : c.unread;
    return n;
}

void ConversationsModel::setShowArchived(bool show)
{
    if (show == m_showArchived)
        return;
    m_showArchived = show;
    emit showArchivedChanged();
    reload();
}

QVariantMap ConversationsModel::find(const QString &token) const
{
    for (const Store::Conversation &c : m_every) {
        if (c.token == token) {
            return { { QStringLiteral("token"), c.token },
                     { QStringLiteral("displayName"), c.displayName },
                     { QStringLiteral("readOnly"), c.readOnly },
                     { QStringLiteral("found"), true } };
        }
    }
    return { { QStringLiteral("token"), token }, { QStringLiteral("displayName"), QString() },
             { QStringLiteral("readOnly"), false }, { QStringLiteral("found"), false } };
}

QVariantList ConversationsModel::unreadList(int max) const
{
    QVector<Store::Conversation> unread;
    for (const Store::Conversation &c : m_every) {
        if (c.unread > 0 && !c.archived)
            unread << c;
    }
    std::stable_sort(unread.begin(), unread.end(), [](const Store::Conversation &a, const Store::Conversation &b) {
        return a.lastActivity > b.lastActivity;
    });
    QVariantList list;
    for (int i = 0; i < unread.size() && i < max; ++i) {
        const Store::Conversation &c = unread.at(i);
        list << QVariantMap{ { QStringLiteral("token"), c.token },
                             { QStringLiteral("type"), c.type },
                             { QStringLiteral("name"), c.name },
                             { QStringLiteral("displayName"), c.displayName },
                             { QStringLiteral("avatarVersion"), c.avatarVersion },
                             { QStringLiteral("unread"), c.unread },
                             { QStringLiteral("mention"), c.unreadMention } };
    }
    return list;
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
