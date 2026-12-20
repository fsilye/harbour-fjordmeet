// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_MESSAGESEARCHMODEL_H
#define FJORDMEET_MESSAGESEARCHMODEL_H

#include <QAbstractListModel>
#include <QTimer>
#include <QVariantMap>
#include <QVector>

// Searching the messages of one conversation (0.10), newest first: first
// in the messages on the phone, at once and also offline, then on the
// server (the unified search, provider talk-message-current), which also
// knows older messages. QML type FjordMeet 1.0 MessageSearchModel.
class MessageSearchModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY settingsChanged)
    Q_PROPERTY(QString term READ term WRITE setTerm NOTIFY settingsChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    // Waiting for the server
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    // The server could not search: only what is on the phone is shown
    Q_PROPERTY(QString serverError READ serverError NOTIFY loadingChanged)
    Q_PROPERTY(bool canFetchMore READ canFetchMoreFromServer NOTIFY loadingChanged)

public:
    enum Roles {
        MessageIdRole = Qt::UserRole + 1,
        ActorNameRole,
        TextRole,
        TimestampRole      // QDateTime
    };

    explicit MessageSearchModel(QObject *parent = nullptr);

    QString token() const { return m_token; }
    void setToken(const QString &token);
    QString term() const { return m_term; }
    void setTerm(const QString &term);
    bool loading() const { return m_loading; }
    QString serverError() const { return m_serverError; }
    bool canFetchMoreFromServer() const { return !m_cursor.isEmpty() && !m_loading; }

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void fetchMoreFromServer();

signals:
    void settingsChanged();
    void countChanged();
    void loadingChanged();

private:
    static const int PageSize = 25;
    void search();
    void searchLocal();
    void searchServer(const QString &cursor);
    void add(const QVector<QVariantMap> &items);

    QString m_token;
    QString m_term;
    bool m_loading = false;
    QString m_serverError;
    QString m_cursor;
    int m_generation = 0;
    QTimer m_delay;
    QVector<QVariantMap> m_rows;
};

#endif
