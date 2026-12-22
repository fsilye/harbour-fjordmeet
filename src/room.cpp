// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "room.h"
#include "ocs.h"
#include "syncengine.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcRoom, "fjordmeet.room", QtInfoMsg)

Room::Room(QObject *parent)
    : QObject(parent)
{
}

void Room::setToken(const QString &token)
{
    if (token == m_token)
        return;
    m_token = token;
    m_data.clear();
    emit tokenChanged();
    emit dataChanged();
    refresh();
}

bool Room::canModerate() const
{
    const int type = m_data.value(QStringLiteral("participantType")).toInt();
    return type == Owner || type == Moderator || type == GuestModerator;
}

QString Room::base() const
{
    return Ocs::spreed(QStringLiteral("v4/room/") + Ocs::part(m_token));
}

void Room::setData(const QVariantMap &data)
{
    m_data = data;
    emit dataChanged();
}

void Room::refresh()
{
    if (m_token.isEmpty())
        return;
    m_loading = true;
    emit loadingChanged();
    Ocs::send(this, "GET", base(), QVariantMap(), [this](int status, const QJsonValue &data, const QString &detail) {
        m_loading = false;
        emit loadingChanged();
        if (Ocs::ok(status))
            setData(data.toObject().toVariantMap());
        else
            emit actionFailed(QStringLiteral("refresh"), detail);
    });
}

void Room::act(const QString &action, const QByteArray &verb, const QString &path, const QVariantMap &params)
{
    if (m_token.isEmpty())
        return;
    Ocs::send(this, verb, path, params, [this, action](int status, const QJsonValue &, const QString &detail) {
        if (!Ocs::ok(status)) {
            qCInfo(lcRoom) << m_token << action << "failed" << detail;
            emit actionFailed(action, detail);
            return;
        }
        qCInfo(lcRoom) << m_token << action;
        if (SyncEngine *sync = SyncEngine::instance())
            sync->syncAll();
        emit actionDone(action);
        if (action == QStringLiteral("leave") || action == QStringLiteral("remove"))
            emit gone();
        else
            refresh();
    });
}

void Room::scheduleMeeting(const QString &calendarUri, const QDateTime &start, const QDateTime &end,
                           const QString &title, const QString &description,
                           bool inviteAll, const QVariantList &attendeeIds)
{
    if (m_token.isEmpty())
        return;
    // JSON: Talk compares the attendee ids as numbers, which a form can't send
    QJsonObject body {
        { QStringLiteral("calendarUri"), calendarUri },
        { QStringLiteral("start"), double(start.toMSecsSinceEpoch() / 1000) },
        { QStringLiteral("end"), double(end.toMSecsSinceEpoch() / 1000) },
    };
    if (!title.trimmed().isEmpty())
        body.insert(QStringLiteral("title"), title.trimmed());
    if (!description.trimmed().isEmpty())
        body.insert(QStringLiteral("description"), description.trimmed());
    if (!inviteAll) {
        QJsonArray ids;
        for (const QVariant &id : attendeeIds)
            ids.append(id.toInt());
        body.insert(QStringLiteral("attendeeIds"), ids);
    }
    const QString action = QStringLiteral("meeting");
    Ocs::sendJson(this, "POST", base() + QStringLiteral("/meeting"), body,
                  [this, action](int status, const QJsonValue &, const QString &detail) {
        if (!Ocs::ok(status)) {
            qCInfo(lcRoom) << m_token << action << "failed" << detail;
            emit actionFailed(action, detail);
            return;
        }
        qCInfo(lcRoom) << m_token << action;
        emit actionDone(action);
    });
}

void Room::setNotificationLevel(int level)
{
    act(QStringLiteral("notificationLevel"), "POST", base() + QStringLiteral("/notify"),
        { { QStringLiteral("level"), level } });
}

void Room::setNotifyCalls(bool on)
{
    act(QStringLiteral("notifyCalls"), "POST", base() + QStringLiteral("/notify-calls"),
        { { QStringLiteral("level"), on ? 1 : 0 } });
}

void Room::setFavorite(bool on)
{
    act(QStringLiteral("favorite"), on ? "POST" : "DELETE", base() + QStringLiteral("/favorite"));
}

void Room::setArchived(bool on)
{
    act(QStringLiteral("archive"), on ? "POST" : "DELETE", base() + QStringLiteral("/archive"));
}

void Room::rename(const QString &name)
{
    if (name.trimmed().isEmpty())
        return;
    act(QStringLiteral("rename"), "PUT", base(), { { QStringLiteral("roomName"), name.trimmed() } });
}

void Room::setDescription(const QString &description)
{
    act(QStringLiteral("description"), "PUT", base() + QStringLiteral("/description"),
        { { QStringLiteral("description"), description.trimmed() } });
}

void Room::setLobby(bool on)
{
    act(QStringLiteral("lobby"), "PUT", base() + QStringLiteral("/webinar/lobby"),
        { { QStringLiteral("state"), on ? 1 : 0 } });
}

void Room::setGuestsAllowed(bool on)
{
    act(QStringLiteral("guests"), on ? "POST" : "DELETE", base() + QStringLiteral("/public"));
}

void Room::setListable(int scope)
{
    act(QStringLiteral("listable"), "PUT", base() + QStringLiteral("/listable"),
        { { QStringLiteral("scope"), qBound(0, scope, 2) } });
}

void Room::leave()
{
    act(QStringLiteral("leave"), "DELETE", base() + QStringLiteral("/participants/self"));
}

void Room::remove()
{
    act(QStringLiteral("remove"), "DELETE", base());
}

void Room::join()
{
    act(QStringLiteral("join"), "POST", base() + QStringLiteral("/participants/active"));
}

void Room::createOneToOne(const QString &userId)
{
    create({ { QStringLiteral("roomType"), 1 }, { QStringLiteral("invite"), userId } });
}

void Room::createGroup(const QString &name, const QString &invite, const QString &source)
{
    QVariantMap params{ { QStringLiteral("roomType"), 2 } };
    if (!name.trimmed().isEmpty())
        params.insert(QStringLiteral("roomName"), name.trimmed());
    if (!invite.isEmpty()) {
        params.insert(QStringLiteral("invite"), invite);
        params.insert(QStringLiteral("source"), source.isEmpty() ? QStringLiteral("groups") : source);
    }
    create(params);
}

void Room::create(const QVariantMap &params)
{
    Ocs::send(this, "POST", Ocs::spreed(QStringLiteral("v4/room")), params,
              [this](int status, const QJsonValue &data, const QString &detail) {
        if (!Ocs::ok(status)) {
            qCInfo(lcRoom) << "create failed" << detail;
            emit actionFailed(QStringLiteral("create"), detail);
            return;
        }
        const QJsonObject room = data.toObject();
        if (SyncEngine *sync = SyncEngine::instance())
            sync->syncAll();
        emit created(room.value(QStringLiteral("token")).toString(),
                     room.value(QStringLiteral("displayName")).toString());
    });
}
