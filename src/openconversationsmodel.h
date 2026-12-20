// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_OPENCONVERSATIONSMODEL_H
#define FJORDMEET_OPENCONVERSATIONSMODEL_H

#include <QAbstractListModel>
#include <QJsonObject>
#include <QTimer>
#include <QVector>

// Open conversations the user may join (listed rooms, 0.9). QML type
// FjordMeet 1.0 OpenConversationsModel.
class OpenConversationsModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    // Why the list could not be fetched, else empty
    Q_PROPERTY(QString error READ error NOTIFY loadingChanged)

public:
    enum Roles {
        TokenRole = Qt::UserRole + 1,
        DisplayNameRole,
        DescriptionRole,
        TypeRole,
        NameRole,
        AvatarVersionRole
    };

    explicit OpenConversationsModel(QObject *parent = nullptr);

    QString search() const { return m_search; }
    void setSearch(const QString &search);
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void refresh();

signals:
    void searchChanged();
    void countChanged();
    void loadingChanged();

private:
    QString m_search;
    bool m_loading = false;
    QString m_error;
    int m_generation = 0;
    QTimer m_delay;
    QVector<QJsonObject> m_rows;
};

#endif
