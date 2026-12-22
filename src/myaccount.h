// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_MYACCOUNT_H
#define FJORDMEET_MYACCOUNT_H

#include <QDateTime>
#include <QObject>
#include <QTimer>
#include <QVariantList>

class Account;
class Notifier;
class Settings;

/*
 * My account (0.12.4, mockups I-K): the user's status and status message
 * (Nextcloud's user_status API, the same as Talk on the web), the
 * predefined status messages, the space used (cloud/user) and the size of
 * the Talk folder (WebDAV). Context property "myAccount". Log category
 * fjordmeet.account.
 *
 * status: "online", "away", "dnd", "busy", "invisible", "offline", or ""
 * before it is known. Do not disturb in Settings is the same choice: the
 * notifier keeps them together.
 *
 * In a meeting (0.15): Nextcloud 28 and newer set "busy" with the message
 * "In a meeting" (messageId "meeting", 📅; "busy-tentative" for a maybe)
 * from the user's calendar, each time the status is fetched (GET
 * user_status; nothing else checks the calendar). With calendarStatus in
 * Settings, FjordMeet fetches it every 5 minutes, also in the background,
 * so it comes and goes on time. Without, FjordMeet doesn't ask on its
 * own; the server still sets it when the status is fetched (at the start,
 * on the account page) or when Nextcloud on the web asks.
 */
class MyAccount : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString icon READ icon NOTIFY statusChanged)
    Q_PROPERTY(QString message READ message NOTIFY statusChanged)
    Q_PROPERTY(QString messageId READ messageId NOTIFY statusChanged)
    // When the message goes away; invalid: it stays
    Q_PROPERTY(QDateTime clearAt READ clearAt NOTIFY statusChanged)
    // The status is from the calendar: in a meeting (0.15)
    Q_PROPERTY(bool inMeeting READ inMeeting NOTIFY statusChanged)
    // [{id, icon, message, clearKind}] (clearKind as StatusFormat::kindOf)
    Q_PROPERTY(QVariantList predefined READ predefined NOTIFY predefinedChanged)
    Q_PROPERTY(QString email READ email NOTIFY detailsChanged)
    // Bytes; total -1 when there is no limit; -1 before they are known
    Q_PROPERTY(qint64 used READ used NOTIFY detailsChanged)
    Q_PROPERTY(qint64 total READ total NOTIFY detailsChanged)
    Q_PROPERTY(qint64 talkFolderSize READ talkFolderSize NOTIFY detailsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // What the last change or fetch that failed said, else ""
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    MyAccount(Account *account, Notifier *notifier, Settings *settings, QObject *parent = nullptr);

    QString status() const { return m_status; }
    QString icon() const { return m_icon; }
    QString message() const { return m_message; }
    QString messageId() const { return m_messageId; }
    QDateTime clearAt() const { return m_clearAt; }
    bool inMeeting() const { return isCalendarMessage(m_messageId); }
    static bool isCalendarMessage(const QString &messageId);
    QVariantList predefined() const { return m_predefined; }
    QString email() const { return m_email; }
    qint64 used() const { return m_used; }
    qint64 total() const { return m_total; }
    qint64 talkFolderSize() const { return m_talkFolderSize; }
    bool busy() const { return m_pending > 0; }
    QString error() const { return m_error; }

    // Fetches the status; with details also the predefined messages, the
    // space and the Talk folder (for the account page)
    Q_INVOKABLE void refresh(bool details = false);
    // "online", "away", "dnd", "invisible"
    Q_INVOKABLE void setStatus(const QString &status);
    // A message of the user's own; clearKind as on the status page
    // ("never", "30m", "1h", "4h", "day", "week")
    Q_INVOKABLE void setMessage(const QString &icon, const QString &message, const QString &clearKind);
    // One of the predefined messages (the server shows it in the user's language)
    Q_INVOKABLE void setPredefined(const QString &id, const QString &clearKind);
    Q_INVOKABLE void clearMessage();

signals:
    void statusChanged();
    void predefinedChanged();
    void detailsChanged();
    void busyChanged();
    void errorChanged();
    // A change was stored on the server
    void saved();

private:
    // withStatus false: only the message (the answer to a message change
    // may carry the status from before a change sent at the same time)
    void read(const QJsonObject &data, bool withStatus = true);
    void fetchTalkFolder();
    void begin();
    void end(int status, const QString &detail);
    void setError(const QString &error);
    void reset();
    void heartbeat();
    void followCalendar();

    Account *m_account;
    Notifier *m_notifier;
    Settings *m_settings;
    QString m_status;
    QString m_icon;
    QString m_message;
    QString m_messageId;
    QDateTime m_clearAt;
    QVariantList m_predefined;
    QString m_email;
    qint64 m_used = -1;
    qint64 m_total = -1;
    qint64 m_talkFolderSize = -1;
    int m_pending = 0;
    QString m_error;
    // Tells the server the user is active while the app is in front, as
    // Talk on the web does, so the automatic status is right (0.12.5)
    QTimer m_heartbeat;
    // Fetches the status every 5 minutes for the calendar's meetings (0.15)
    QTimer m_calendarTimer;
};

#endif
