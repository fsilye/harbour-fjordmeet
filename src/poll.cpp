// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "poll.h"
#include "account.h"
#include "ocs.h"

#include <QJsonObject>
#include <QStringList>

Poll::Poll(QObject *parent)
    : QObject(parent)
{
}

void Poll::setToken(const QString &token)
{
    if (token == m_token)
        return;
    m_token = token;
    emit idChanged();
    refresh();
}

void Poll::setPollId(int id)
{
    if (id == m_pollId)
        return;
    m_pollId = id;
    emit idChanged();
    refresh();
}

QString Poll::question() const { return m_data.value(QStringLiteral("question")).toString(); }
QString Poll::author() const { return m_data.value(QStringLiteral("actorDisplayName")).toString(); }
int Poll::numVoters() const { return m_data.value(QStringLiteral("numVoters")).toInt(); }
int Poll::maxVotes() const { return m_data.value(QStringLiteral("maxVotes")).toInt(); }
bool Poll::voted() const { return !m_data.value(QStringLiteral("votedSelf")).toList().isEmpty(); }
bool Poll::closed() const { return m_data.value(QStringLiteral("status")).toInt() == 1; }
bool Poll::hiddenResults() const { return m_data.value(QStringLiteral("resultMode")).toInt() == 1; }

bool Poll::resultsVisible() const
{
    // Talk sends the votes only when the user may see them
    return closed() || (voted() && m_data.contains(QStringLiteral("votes")));
}

bool Poll::canClose() const
{
    if (closed() || m_data.isEmpty())
        return false;
    const bool mine = m_data.value(QStringLiteral("actorType")).toString() == QStringLiteral("users")
            && !m_me.isEmpty() && m_data.value(QStringLiteral("actorId")).toString() == m_me;
    return mine || m_moderator;
}

void Poll::setModerator(bool value)
{
    if (value == m_moderator)
        return;
    m_moderator = value;
    emit changed();
}

void Poll::setData(const QVariantMap &data, const QString &me)
{
    m_data = data;
    if (!me.isEmpty())
        m_me = me;
    m_options.clear();
    const QVariantList texts = data.value(QStringLiteral("options")).toList();
    const QVariantMap votes = data.value(QStringLiteral("votes")).toMap();
    QList<int> self;
    for (const QVariant &value : data.value(QStringLiteral("votedSelf")).toList())
        self << value.toInt();
    int total = 0;
    for (auto it = votes.constBegin(); it != votes.constEnd(); ++it)
        total += it.value().toInt();
    for (int i = 0; i < texts.size(); ++i) {
        const int count = votes.value(QStringLiteral("option-%1").arg(i)).toInt();
        QVariantMap option;
        option.insert(QStringLiteral("index"), i);
        option.insert(QStringLiteral("text"), texts.at(i).toString());
        option.insert(QStringLiteral("votes"), count);
        option.insert(QStringLiteral("share"), total > 0 ? double(count) / total : 0.0);
        option.insert(QStringLiteral("self"), self.contains(i));
        m_options << option;
    }
    emit changed();
}

QString Poll::path() const
{
    return Ocs::spreed(QStringLiteral("v1/poll/%1/%2").arg(Ocs::part(m_token)).arg(m_pollId));
}

void Poll::setLoading(bool value)
{
    if (value == m_loading)
        return;
    m_loading = value;
    emit loadingChanged();
}

void Poll::answer(int status, const QVariantMap &data, const QString &detail)
{
    setLoading(false);
    if (Ocs::ok(status) && !data.isEmpty()) {
        Account *account = Account::current();
        setData(data, account ? account->userId() : QString());
    } else if (!Ocs::ok(status)) {
        emit failed(detail);
    }
}

void Poll::refresh()
{
    if (m_token.isEmpty() || m_pollId <= 0)
        return;
    setLoading(true);
    Ocs::send(this, "GET", path(), QVariantMap(), [this](int status, const QJsonValue &data, const QString &detail) {
        answer(status, data.toObject().toVariantMap(), detail);
    });
}

void Poll::vote(const QVariantList &optionIndexes)
{
    if (m_token.isEmpty() || m_pollId <= 0 || m_loading)
        return;
    QStringList ids;
    for (const QVariant &value : optionIndexes)
        ids << QString::number(value.toInt());
    QVariantMap params;
    params.insert(QStringLiteral("optionIds"), ids);
    setLoading(true);
    Ocs::send(this, "POST", path(), params, [this](int status, const QJsonValue &data, const QString &detail) {
        answer(status, data.toObject().toVariantMap(), detail);
    });
}

void Poll::close()
{
    if (m_token.isEmpty() || m_pollId <= 0 || m_loading)
        return;
    setLoading(true);
    Ocs::send(this, "DELETE", path(), QVariantMap(), [this](int status, const QJsonValue &data, const QString &detail) {
        answer(status, data.toObject().toVariantMap(), detail);
    });
}
