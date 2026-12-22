// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_PARTICIPANTSMODEL_H
#define FJORDMEET_PARTICIPANTSMODEL_H

#include <QAbstractListModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QVector>

// The participants of a conversation (0.9, mockup E): owner and
// moderators first, then users, then guests, each by name. Moderators may
// add, remove and promote. QML type FjordMeet 1.0 ParticipantsModel.
class ParticipantsModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY tokenChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    // Others than me in the call now (0.14.2: the ring-back tone stops)
    Q_PROPERTY(int othersInCall READ othersInCall NOTIFY countChanged)
    // I am in the call (0.14.3: the call page stops pressing Join)
    Q_PROPERTY(bool meInCall READ meInCall NOTIFY countChanged)

public:
    enum Roles {
        AttendeeIdRole = Qt::UserRole + 1,
        ActorTypeRole,      // users, guests, emails, groups, circles, federated_users
        ActorIdRole,
        DisplayNameRole,
        ParticipantTypeRole, // Room::ParticipantType
        StatusRole,         // online, away, dnd, offline or empty
        StatusMessageRole,
        InCallRole,
        IsMeRole
    };

    explicit ParticipantsModel(QObject *parent = nullptr);

    QString token() const { return m_token; }
    void setToken(const QString &token);
    bool loading() const { return m_loading; }
    int othersInCall() const;
    bool meInCall() const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void refresh();
    // source: users, groups, circles or emails
    Q_INVOKABLE void add(const QString &id, const QString &source);
    Q_INVOKABLE void remove(int attendeeId);
    Q_INVOKABLE void setModerator(int attendeeId, bool on);

    // For tests: the order of the list
    static void sortParticipants(QVector<QJsonObject> &list, const QString &me);

signals:
    void tokenChanged();
    void countChanged();
    void loadingChanged();
    void actionDone(const QString &action);
    void actionFailed(const QString &action, const QString &detail);

private:
    void act(const QString &action, const QByteArray &verb, const QString &path, const QVariantMap &params);

    QString m_token;
    QVector<QJsonObject> m_rows;
    bool m_loading = false;
};

#endif
