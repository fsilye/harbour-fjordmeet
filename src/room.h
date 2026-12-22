// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_ROOM_H
#define FJORDMEET_ROOM_H

#include <QDateTime>
#include <QObject>
#include <QVariantMap>

// One conversation's settings and what can be done with it (0.9, mockup
// E), read fresh from the server (GET v4/room/{token}); and making new
// conversations (mockup F). After a change the conversation is read again
// and the list is updated. QML type FjordMeet 1.0 Room.
class Room : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY tokenChanged)
    // The room as Talk sends it: displayName, type, description,
    // notificationLevel, notificationCalls, isFavorite, lobbyState,
    // listable, participantType, canLeaveConversation, canDeleteConversation,
    // readOnly, isArchived, … (empty until loaded)
    Q_PROPERTY(QVariantMap data READ data NOTIFY dataChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    // The user is owner or moderator here
    Q_PROPERTY(bool canModerate READ canModerate NOTIFY dataChanged)

public:
    // Talk's participant types
    enum ParticipantType {
        Owner = 1,
        Moderator = 2,
        User = 3,
        Guest = 4,
        UserSelfJoined = 5,
        GuestModerator = 6
    };
    Q_ENUM(ParticipantType)

    explicit Room(QObject *parent = nullptr);

    QString token() const { return m_token; }
    void setToken(const QString &token);
    QVariantMap data() const { return m_data; }
    bool loading() const { return m_loading; }
    bool canModerate() const;

    Q_INVOKABLE void refresh();

    // level: 1 all messages, 2 mentions, 3 never (0: the server's default)
    Q_INVOKABLE void setNotificationLevel(int level);
    Q_INVOKABLE void setNotifyCalls(bool on);
    Q_INVOKABLE void setFavorite(bool on);
    Q_INVOKABLE void setArchived(bool on);
    Q_INVOKABLE void rename(const QString &name);
    Q_INVOKABLE void setDescription(const QString &description);
    Q_INVOKABLE void setLobby(bool on);
    // Guests may join by the link (a public conversation)
    Q_INVOKABLE void setGuestsAllowed(bool on);
    // Who finds it under open conversations: 0 nobody, 1 users, 2 also guest accounts
    Q_INVOKABLE void setListable(int scope);
    Q_INVOKABLE void leave();
    Q_INVOKABLE void remove();
    // Joins an open conversation the user is not in yet
    Q_INVOKABLE void join();

    // New conversations; created() follows
    Q_INVOKABLE void createOneToOne(const QString &userId);
    // name may be empty when invite names a group or team (its name is used)
    Q_INVOKABLE void createGroup(const QString &name, const QString &invite = QString(),
                                 const QString &source = QString());

    // A meeting in the user's calendar for this conversation (0.16; Talk 21,
    // feature "schedule-meeting", moderators): Talk makes the event, with
    // the call link as its place, and invites by email. attendeeIds: the
    // participants to invite; everyone when inviteAll. Title and
    // description may be empty (Talk then takes the conversation's).
    // actionDone("meeting") or actionFailed("meeting", detail), detail
    // ending in Talk's reason: calendar, email, start, end or conversation
    Q_INVOKABLE void scheduleMeeting(const QString &calendarUri, const QDateTime &start, const QDateTime &end,
                                     const QString &title, const QString &description,
                                     bool inviteAll, const QVariantList &attendeeIds);

signals:
    void tokenChanged();
    void dataChanged();
    void loadingChanged();
    // action: as the method names it ("rename", "leave", …)
    void actionDone(const QString &action);
    void actionFailed(const QString &action, const QString &detail);
    void created(const QString &token, const QString &displayName);
    // Left or deleted: the conversation is gone for the user
    void gone();

private:
    void act(const QString &action, const QByteArray &verb, const QString &path,
             const QVariantMap &params = QVariantMap());
    void create(const QVariantMap &params);
    void setData(const QVariantMap &data);
    QString base() const;

    QString m_token;
    QVariantMap m_data;
    bool m_loading = false;
};

#endif
