// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_CONVERSATIONSMODEL_H
#define FJORDMEET_CONVERSATIONSMODEL_H

#include <QAbstractListModel>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include "store.h"

class SyncEngine;

// The user's conversations (mockup A), read from the local database:
// favourites first, then the most recent. Archived conversations are left
// out. filter keeps only conversations whose name contains the text.
// SyncEngine updates the database; this model follows it.
class ConversationsModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    // Conversations in the database, whatever the filter
    Q_PROPERTY(int total READ total NOTIFY countChanged)
    // Some of the shown conversations are favourites: the list then has sections
    Q_PROPERTY(bool hasFavorites READ hasFavorites NOTIFY countChanged)
    // For the cover: conversations with unread messages, and the messages
    // Archived conversations instead of the others
    Q_PROPERTY(bool showArchived READ showArchived WRITE setShowArchived NOTIFY showArchivedChanged)
    Q_PROPERTY(int archivedCount READ archivedCount NOTIFY countChanged)
    Q_PROPERTY(int unreadConversations READ unreadConversations NOTIFY unreadChanged)
    Q_PROPERTY(int unreadMessages READ unreadMessages NOTIFY unreadChanged)

public:
    enum Roles {
        TokenRole = Qt::UserRole + 1,
        TypeRole,           // Store::Type
        NameRole,           // one-to-one: the other user's id, for the avatar
        DisplayNameRole,
        UnreadRole,
        MentionRole,        // an unread mention of you or of everybody
        MentionDirectRole,  // an unread mention of you
        FavoriteRole,
        HasCallRole,
        ReadOnlyRole,
        LastActivityRole,   // QDateTime, invalid if none
        LastActorRole,      // name of who wrote the last message, empty for system messages
        LastActorIsMeRole,
        LastTextRole,
        LastDeletedRole,
        AvatarVersionRole,
        StatusRole,         // online, away, dnd, offline or empty
        SectionRole         // "favorites" or "conversations"
    };

    explicit ConversationsModel(SyncEngine *sync, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString filter() const { return m_filter; }
    void setFilter(const QString &filter);
    int total() const { return m_all.size(); }
    bool hasFavorites() const { return !m_shown.isEmpty() && m_shown.first().favorite; }
    bool showArchived() const { return m_showArchived; }
    void setShowArchived(bool show);
    int archivedCount() const { return m_archivedCount; }
    int unreadConversations() const;
    int unreadMessages() const;

    // { token, displayName, readOnly, found } of a conversation, also a filtered-out one
    Q_INVOKABLE QVariantMap find(const QString &token) const;
    // The newest conversations with unread messages: [{ displayName, unread, mention }]
    Q_INVOKABLE QVariantList unreadList(int max) const;

signals:
    void filterChanged();
    void countChanged();
    void unreadChanged();
    void showArchivedChanged();

private:
    void reload();
    void applyFilter();

    QVector<Store::Conversation> m_every;   // also the archived ones
    QVector<Store::Conversation> m_all;     // archived or not, as showArchived says
    bool m_showArchived = false;
    int m_archivedCount = 0;
    QVector<Store::Conversation> m_shown;
    QString m_filter;
};

#endif
