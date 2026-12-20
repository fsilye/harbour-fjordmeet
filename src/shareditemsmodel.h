// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_SHAREDITEMSMODEL_H
#define FJORDMEET_SHAREDITEMSMODEL_H

#include <QAbstractListModel>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

// What has been shared in a conversation (0.10, mockup E), newest first.
// With objectType empty it reads the overview (share/overview) and tells
// in types which kinds have something; with objectType set ("media",
// "file", "voice", "audio", "poll", "location", "deckcard", "other",
// "recording") it lists that kind, more with fetchMore(). Talk keeps no
// list of links, so there is none here. QML type FjordMeet 1.0
// SharedItemsModel.
class SharedItemsModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY settingsChanged)
    Q_PROPERTY(QString objectType READ objectType WRITE setObjectType NOTIFY settingsChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool atEnd READ atEnd NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY loadingChanged)
    // The overview: kinds with something shared, in Talk's order
    Q_PROPERTY(QStringList types READ types NOTIFY typesChanged)
    // The overview: {kind: number of items, at most OverviewLimit}
    Q_PROPERTY(QVariantMap typeCounts READ typeCounts NOTIFY typesChanged)
    Q_PROPERTY(int overviewLimit READ overviewLimit CONSTANT)

public:
    enum Roles {
        MessageIdRole = Qt::UserRole + 1,
        ActorNameRole,
        TimestampRole,     // QDateTime
        TextRole,
        KindRole,
        NameRole,
        LinkRole,
        PollIdRole,
        FileRole
    };

    explicit SharedItemsModel(QObject *parent = nullptr);

    QString token() const { return m_token; }
    void setToken(const QString &token);
    QString objectType() const { return m_objectType; }
    void setObjectType(const QString &type);
    bool loading() const { return m_loading; }
    bool atEnd() const { return m_atEnd; }
    QString error() const { return m_error; }
    QStringList types() const { return m_types; }
    QVariantMap typeCounts() const { return m_counts; }
    int overviewLimit() const { return OverviewLimit; }

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void fetchMore();

signals:
    void settingsChanged();
    void countChanged();
    void loadingChanged();
    void typesChanged();

private:
    static const int OverviewLimit = 7;
    static const int PageSize = 50;
    void request(bool more);
    void setLoading(bool loading, const QString &error = QString());

    QString m_token;
    QString m_objectType;
    bool m_loading = false;
    bool m_atEnd = false;
    QString m_error;
    int m_generation = 0;
    QStringList m_types;
    QVariantMap m_counts;
    QVector<QVariantMap> m_rows;
};

#endif
