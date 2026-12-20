// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mentionsmodel.h"
#include "account.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrl>

MentionsModel::MentionsModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_delay.setSingleShot(true);
    m_delay.setInterval(250);   // wait for the next key before asking
    connect(&m_delay, &QTimer::timeout, this, &MentionsModel::fetch);
}

QString MentionsModel::mentionText(const QString &id)
{
    static const QRegularExpression simple(QStringLiteral("^[A-Za-z0-9_.@'-]+$"));
    return simple.match(id).hasMatch() ? id : QLatin1Char('"') + id + QLatin1Char('"');
}

void MentionsModel::setToken(const QString &token)
{
    if (token != m_token) {
        m_token = token;
        emit tokenChanged();
    }
}

void MentionsModel::find(const QString &search)
{
    if (m_searching && search == m_search)
        return;
    m_search = search;
    m_searching = true;
    if (m_reply)
        m_reply->abort();
    m_delay.start();
}

void MentionsModel::clear()
{
    m_searching = false;
    m_delay.stop();
    if (m_reply)
        m_reply->abort();
    if (!m_items.isEmpty()) {
        beginResetModel();
        m_items.clear();
        endResetModel();
        emit countChanged();
    }
}

void MentionsModel::fetch()
{
    Account *account = Account::current();
    if (!account || !account->loggedIn() || m_token.isEmpty() || !m_searching)
        return;
    const QString path = QStringLiteral("/ocs/v2.php/apps/spreed/api/v1/chat/%1/mentions?format=json&limit=20&search=%2")
            .arg(QString::fromLatin1(QUrl::toPercentEncoding(m_token)),
                 QString::fromLatin1(QUrl::toPercentEncoding(m_search)));
    m_reply = account->network()->get(account->apiRequest(path));
    QNetworkReply *reply = m_reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply != m_reply)
            return;
        m_reply = nullptr;
        if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200 || !m_searching)
            return;
        const QJsonArray list = QJsonDocument::fromJson(reply->readAll()).object()
                .value(QStringLiteral("ocs")).toObject().value(QStringLiteral("data")).toArray();
        beginResetModel();
        m_items.clear();
        for (const QJsonValue &value : list) {
            const QJsonObject o = value.toObject();
            const QString id = o.value(QStringLiteral("id")).toString();
            const QString source = o.value(QStringLiteral("source")).toString();
            // Talk 17.1 and newer say how to write it; older servers need group/ for groups
            QString mention = o.value(QStringLiteral("mentionId")).toString();
            if (mention.isEmpty())
                mention = source == QStringLiteral("groups") ? QStringLiteral("group/") + id : id;
            Item item;
            item.mention = mentionText(mention);
            item.label = o.value(QStringLiteral("label")).toString();
            item.source = source;
            item.uid = source == QStringLiteral("users") ? id : QString();
            m_items << item;
        }
        endResetModel();
        emit countChanged();
    });
}

int MentionsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant MentionsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return QVariant();
    const Item &item = m_items.at(index.row());
    switch (role) {
    case MentionRole: return item.mention;
    case LabelRole: return item.label;
    case SourceRole: return item.source;
    case UidRole: return item.uid;
    default: return QVariant();
    }
}

QHash<int, QByteArray> MentionsModel::roleNames() const
{
    return { { MentionRole, "mention" }, { LabelRole, "label" }, { SourceRole, "source" }, { UidRole, "uid" } };
}
