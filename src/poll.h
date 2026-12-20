// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_POLL_H
#define FJORDMEET_POLL_H

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

// One poll in a conversation (0.10, mockup D): read it, vote, and close it
// when the user made it or moderates. GET/POST/DELETE v1/poll/{token}/{id}.
// QML type FjordMeet 1.0 Poll.
class Poll : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY idChanged)
    Q_PROPERTY(int pollId READ pollId WRITE setPollId NOTIFY idChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
    Q_PROPERTY(QString question READ question NOTIFY changed)
    Q_PROPERTY(QString author READ author NOTIFY changed)
    // [{index, text, votes, share (0..1), self}]
    Q_PROPERTY(QVariantList options READ options NOTIFY changed)
    Q_PROPERTY(int numVoters READ numVoters NOTIFY changed)
    Q_PROPERTY(int maxVotes READ maxVotes NOTIFY changed)        // 0: as many as wanted
    Q_PROPERTY(bool voted READ voted NOTIFY changed)
    Q_PROPERTY(bool closed READ closed NOTIFY changed)
    Q_PROPERTY(bool hiddenResults READ hiddenResults NOTIFY changed)  // results only once closed
    Q_PROPERTY(bool resultsVisible READ resultsVisible NOTIFY changed)
    // Set from QML: the user moderates the conversation, so may close any poll
    Q_PROPERTY(bool moderator READ moderator WRITE setModerator NOTIFY changed)
    Q_PROPERTY(bool canClose READ canClose NOTIFY changed)

public:
    explicit Poll(QObject *parent = nullptr);

    QString token() const { return m_token; }
    void setToken(const QString &token);
    int pollId() const { return m_pollId; }
    void setPollId(int id);
    bool loading() const { return m_loading; }
    bool loaded() const { return !m_data.isEmpty(); }
    QString question() const;
    QString author() const;
    QVariantList options() const { return m_options; }
    int numVoters() const;
    int maxVotes() const;
    bool voted() const;
    bool closed() const;
    bool hiddenResults() const;
    bool resultsVisible() const;
    bool canClose() const;
    bool moderator() const { return m_moderator; }
    void setModerator(bool value);

    // Fills from a poll as Talk sends it (also used by the tests)
    void setData(const QVariantMap &data, const QString &me = QString());

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void vote(const QVariantList &optionIndexes);
    Q_INVOKABLE void close();

signals:
    void idChanged();
    void loadingChanged();
    void changed();
    void failed(const QString &detail);

private:
    QString path() const;
    void answer(int status, const QVariantMap &data, const QString &detail);
    void setLoading(bool value);

    QString m_token;
    int m_pollId = 0;
    bool m_loading = false;
    bool m_moderator = false;
    QString m_me;
    QVariantMap m_data;
    QVariantList m_options;
};

#endif
