// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_MENTIONSMODEL_H
#define FJORDMEET_MENTIONSMODEL_H

#include <QAbstractListModel>
#include <QPointer>
#include <QTimer>
#include <QVector>

class QNetworkReply;

// Who can be mentioned with @ in a conversation (GET v1/chat/{token}/mentions):
// call find() with the text after the @ (empty: everybody), and the list
// follows a moment later; clear() empties it.
class MentionsModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY tokenChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        MentionRole = Qt::UserRole + 1,   // what to write after the @, quoted if needed
        LabelRole,                        // the name to show
        SourceRole,                       // users, guests, calls, groups, teams, federated_users
        UidRole                           // user id for the picture, or empty
    };

    explicit MentionsModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString token() const { return m_token; }
    void setToken(const QString &token);
    Q_INVOKABLE void find(const QString &search);
    Q_INVOKABLE void clear();

    // "kari" -> "kari", "Ola Berg" -> "\"Ola Berg\"": how Talk reads a mention. Public for tests.
    static QString mentionText(const QString &id);

signals:
    void tokenChanged();
    void countChanged();

private:
    void fetch();

    struct Item { QString mention; QString label; QString source; QString uid; };
    QVector<Item> m_items;
    QString m_token;
    QString m_search;
    bool m_searching = false;
    QTimer m_delay;
    QPointer<QNetworkReply> m_reply;
};

#endif
