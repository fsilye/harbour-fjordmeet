// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "peoplemodel.h"
#include "account.h"
#include "ocs.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

#include <algorithm>

PeopleModel::PeopleModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // Asks when the user stops typing for a moment
    m_delay.setSingleShot(true);
    m_delay.setInterval(300);
    connect(&m_delay, &QTimer::timeout, this, &PeopleModel::fetch);
}

void PeopleModel::setSearch(const QString &search)
{
    if (search == m_search)
        return;
    m_search = search;
    emit searchChanged();
    m_delay.start();
}

void PeopleModel::setToken(const QString &token)
{
    if (token == m_token)
        return;
    m_token = token;
    emit tokenChanged();
    m_delay.start();
}

void PeopleModel::setGroups(bool groups)
{
    if (groups == m_groups)
        return;
    m_groups = groups;
    emit groupsChanged();
    m_delay.start();
}

void PeopleModel::refresh()
{
    m_delay.stop();
    fetch();
}

void PeopleModel::fetch()
{
    // Share types: 0 users, 1 groups, 7 teams (circles)
    QStringList types{ QStringLiteral("0") };
    if (m_groups)
        types << QStringLiteral("1") << QStringLiteral("7");
    const QVariantMap params{
        { QStringLiteral("search"), m_search.trimmed() },
        { QStringLiteral("itemType"), QStringLiteral("call") },
        { QStringLiteral("itemId"), m_token.isEmpty() ? QStringLiteral("new") : m_token },
        { QStringLiteral("shareTypes"), types },
        { QStringLiteral("limit"), 20 },
    };
    const int generation = ++m_generation;
    m_loading = true;
    emit loadingChanged();
    Ocs::send(this, "GET", QStringLiteral("/ocs/v2.php/core/autocomplete/get"), params,
              [this, generation](int status, const QJsonValue &data, const QString &) {
        if (generation != m_generation)
            return;
        m_loading = false;
        emit loadingChanged();
        if (!Ocs::ok(status))
            return;
        const QString me = Account::current() ? Account::current()->userId() : QString();
        QVector<QVariantMap> rows;
        for (const QJsonValue &value : data.toArray()) {
            const QJsonObject o = value.toObject();
            const QString source = o.value(QStringLiteral("source")).toString();
            const QString id = o.value(QStringLiteral("id")).toString();
            if (source == QStringLiteral("users") && id == me)
                continue;
            QString subline = o.value(QStringLiteral("shareWithDisplayNameUnique")).toString();
            if (subline.isEmpty())
                subline = o.value(QStringLiteral("subline")).toString();
            rows << QVariantMap{
                { QStringLiteral("id"), id },
                { QStringLiteral("label"), o.value(QStringLiteral("label")).toString() },
                { QStringLiteral("source"), source },
                { QStringLiteral("subline"), subline },
                { QStringLiteral("section"), source == QStringLiteral("users") ? QStringLiteral("people")
                                                                                : QStringLiteral("groups") },
            };
        }
        std::stable_sort(rows.begin(), rows.end(), [](const QVariantMap &a, const QVariantMap &b) {
            return a.value(QStringLiteral("section")).toString() == QStringLiteral("people")
                    && b.value(QStringLiteral("section")).toString() != QStringLiteral("people");
        });
        beginResetModel();
        m_rows = rows;
        endResetModel();
        emit countChanged();
    });
}

int PeopleModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant PeopleModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return QVariant();
    const QVariantMap &row = m_rows.at(index.row());
    switch (role) {
    case IdRole: return row.value(QStringLiteral("id"));
    case LabelRole: return row.value(QStringLiteral("label"));
    case SourceRole: return row.value(QStringLiteral("source"));
    case SublineRole: return row.value(QStringLiteral("subline"));
    case SectionRole: return row.value(QStringLiteral("section"));
    }
    return QVariant();
}

QHash<int, QByteArray> PeopleModel::roleNames() const
{
    return {
        { IdRole, "id" },
        { LabelRole, "label" },
        { SourceRole, "source" },
        { SublineRole, "subline" },
        { SectionRole, "section" },
    };
}
