// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "participantsmodel.h"
#include "account.h"
#include "ocs.h"

#include <algorithm>

namespace {

QString str(const QJsonObject &o, const char *key)
{
    return o.value(QLatin1String(key)).toString();
}

int typeOf(const QJsonObject &o)
{
    return o.value(QStringLiteral("participantType")).toInt();
}

// Owner, moderators (also guest moderators), users, guests
int rank(const QJsonObject &o)
{
    switch (typeOf(o)) {
    case 1: return 0;
    case 2: case 6: return 1;
    case 3: case 5: return 2;
    default: return 3;
    }
}

}

ParticipantsModel::ParticipantsModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void ParticipantsModel::setToken(const QString &token)
{
    if (token == m_token)
        return;
    m_token = token;
    emit tokenChanged();
    beginResetModel();
    m_rows.clear();
    endResetModel();
    emit countChanged();
    refresh();
}

void ParticipantsModel::sortParticipants(QVector<QJsonObject> &list, const QString &me)
{
    Q_UNUSED(me)
    std::stable_sort(list.begin(), list.end(), [](const QJsonObject &a, const QJsonObject &b) {
        if (rank(a) != rank(b))
            return rank(a) < rank(b);
        return QString::localeAwareCompare(str(a, "displayName"), str(b, "displayName")) < 0;
    });
}

void ParticipantsModel::refresh()
{
    if (m_token.isEmpty())
        return;
    m_loading = true;
    emit loadingChanged();
    const QString path = Ocs::spreed(QStringLiteral("v4/room/") + Ocs::part(m_token) + QStringLiteral("/participants"));
    Ocs::send(this, "GET", path, { { QStringLiteral("includeStatus"), QStringLiteral("true") } },
              [this](int status, const QJsonValue &data, const QString &detail) {
        m_loading = false;
        emit loadingChanged();
        if (!Ocs::ok(status)) {
            emit actionFailed(QStringLiteral("refresh"), detail);
            return;
        }
        QVector<QJsonObject> rows;
        for (const QJsonValue &value : data.toArray())
            rows << value.toObject();
        const QString me = Account::current() ? Account::current()->userId() : QString();
        sortParticipants(rows, me);
        beginResetModel();
        m_rows = rows;
        endResetModel();
        emit countChanged();
    });
}

int ParticipantsModel::othersInCall() const
{
    const QString me = Account::current() ? Account::current()->userId() : QString();
    int n = 0;
    for (const QJsonObject &p : m_rows) {
        const bool isMe = p.value(QStringLiteral("actorType")).toString() == QStringLiteral("users")
                && p.value(QStringLiteral("actorId")).toString() == me;
        if (!isMe && p.value(QStringLiteral("inCall")).toInt() > 0)
            ++n;
    }
    return n;
}

bool ParticipantsModel::meInCall() const
{
    const QString me = Account::current() ? Account::current()->userId() : QString();
    for (const QJsonObject &p : m_rows) {
        if (p.value(QStringLiteral("actorType")).toString() == QStringLiteral("users")
                && p.value(QStringLiteral("actorId")).toString() == me
                && p.value(QStringLiteral("inCall")).toInt() > 0)
            return true;
    }
    return false;
}

void ParticipantsModel::act(const QString &action, const QByteArray &verb, const QString &path, const QVariantMap &params)
{
    Ocs::send(this, verb, path, params, [this, action](int status, const QJsonValue &, const QString &detail) {
        if (!Ocs::ok(status)) {
            emit actionFailed(action, detail);
            return;
        }
        emit actionDone(action);
        refresh();
    });
}

void ParticipantsModel::add(const QString &id, const QString &source)
{
    act(QStringLiteral("add"), "POST",
        Ocs::spreed(QStringLiteral("v4/room/") + Ocs::part(m_token) + QStringLiteral("/participants")),
        { { QStringLiteral("newParticipant"), id },
          { QStringLiteral("source"), source.isEmpty() ? QStringLiteral("users") : source } });
}

void ParticipantsModel::remove(int attendeeId)
{
    act(QStringLiteral("remove"), "DELETE",
        Ocs::spreed(QStringLiteral("v4/room/") + Ocs::part(m_token) + QStringLiteral("/attendees")),
        { { QStringLiteral("attendeeId"), attendeeId } });
}

void ParticipantsModel::setModerator(int attendeeId, bool on)
{
    act(on ? QStringLiteral("promote") : QStringLiteral("demote"), on ? "POST" : "DELETE",
        Ocs::spreed(QStringLiteral("v4/room/") + Ocs::part(m_token) + QStringLiteral("/moderators")),
        { { QStringLiteral("attendeeId"), attendeeId } });
}

int ParticipantsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant ParticipantsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();
    const QJsonObject &p = m_rows.at(index.row());
    switch (role) {
    case AttendeeIdRole: return p.value(QStringLiteral("attendeeId")).toInt();
    case ActorTypeRole: return str(p, "actorType");
    case ActorIdRole: return str(p, "actorId");
    case DisplayNameRole: {
        const QString name = str(p, "displayName");
        return name.isEmpty() ? str(p, "actorId") : name;
    }
    case ParticipantTypeRole: return typeOf(p);
    case StatusRole: return str(p, "status");
    case StatusMessageRole: return str(p, "statusMessage");
    case InCallRole: return p.value(QStringLiteral("inCall")).toInt() > 0;
    case IsMeRole: {
        Account *account = Account::current();
        return account && str(p, "actorType") == QStringLiteral("users") && str(p, "actorId") == account->userId();
    }
    }
    return QVariant();
}

QHash<int, QByteArray> ParticipantsModel::roleNames() const
{
    return {
        { AttendeeIdRole, "attendeeId" },
        { ActorTypeRole, "actorType" },
        { ActorIdRole, "actorId" },
        { DisplayNameRole, "displayName" },
        { ParticipantTypeRole, "participantType" },
        { StatusRole, "status" },
        { StatusMessageRole, "statusMessage" },
        { InCallRole, "inCall" },
        { IsMeRole, "isMe" },
    };
}
