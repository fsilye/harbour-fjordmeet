// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_PEOPLEMODEL_H
#define FJORDMEET_PEOPLEMODEL_H

#include <QAbstractListModel>
#include <QTimer>
#include <QVariantMap>
#include <QVector>

// People, groups and teams to start a conversation with or to add to one
// (0.9, mockup F), from the server's autocomplete; users first. QML type
// FjordMeet 1.0 PeopleModel.
class PeopleModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    // The conversation to add to: who is in it already is left out; empty: a new one
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY tokenChanged)
    // Also groups and teams (circles)
    Q_PROPERTY(bool groups READ groups WRITE setGroups NOTIFY groupsChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        LabelRole,
        SourceRole,     // users, groups, circles, emails
        SublineRole,    // e.g. the user's e-mail or id
        SectionRole     // "people" or "groups"
    };

    explicit PeopleModel(QObject *parent = nullptr);

    QString search() const { return m_search; }
    void setSearch(const QString &search);
    QString token() const { return m_token; }
    void setToken(const QString &token);
    bool groups() const { return m_groups; }
    void setGroups(bool groups);
    bool loading() const { return m_loading; }

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void refresh();

signals:
    void searchChanged();
    void tokenChanged();
    void groupsChanged();
    void countChanged();
    void loadingChanged();

private:
    void fetch();

    QString m_search;
    QString m_token;
    bool m_groups = true;
    bool m_loading = false;
    int m_generation = 0;
    QTimer m_delay;
    QVector<QVariantMap> m_rows;
};

#endif
