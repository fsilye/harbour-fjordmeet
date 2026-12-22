// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_SETTINGS_H
#define FJORDMEET_SETTINGS_H

#include <QObject>
#include <QSettings>
#include <QStringList>

// The user's choices in the app, kept with QSettings in the app's own
// config folder (Sailjail allows it). Context property "settings".
class Settings : public QObject
{
    Q_OBJECT
    // Write with the rich text editor (bold, italic, headings, lists, links)
    Q_PROPERTY(bool richTextEditor READ richTextEditor WRITE setRichTextEditor NOTIFY changed)
    // Show notifications for new messages and calls
    Q_PROPERTY(bool notifications READ notifications WRITE setNotifications NOTIFY changed)
    // Keep running without a window when the app is closed, and start when
    // the phone starts, so notifications come also then
    Q_PROPERTY(bool keepRunning READ keepRunning WRITE setKeepRunning NOTIFY changed)
    // How often to ask the server when it has no push (minutes)
    Q_PROPERTY(int checkMinutes READ checkMinutes WRITE setCheckMinutes NOTIFY changed)
    // Notifications without sound and banner
    Q_PROPERTY(bool doNotDisturb READ doNotDisturb WRITE setDoNotDisturb NOTIFY changed)
    // The camera a video call starts with: "front" or "rear" (0.13)
    Q_PROPERTY(QString callCamera READ callCamera WRITE setCallCamera NOTIFY changed)
    // "In a meeting" from the Nextcloud calendar (0.15): the server sets it
    // when asked for the status; on, FjordMeet asks every 5 minutes
    Q_PROPERTY(bool calendarStatus READ calendarStatus WRITE setCalendarStatus NOTIFY changed)
    // The emoji chosen last in the emoji picker, newest first (0.12.1)
    Q_PROPERTY(QStringList recentEmoji READ recentEmoji NOTIFY recentEmojiChanged)

public:
    explicit Settings(QObject *parent = nullptr);

    // Puts every QSettings of the app in ~/.config/<org>/<app>/, the only
    // config folder Sailjail lets the app write (0.11.1). Qt's default,
    // ~/.config/<org>/<app>.conf, is outside it: under Sailjail what was
    // written there was gone when the app ended, the login with it. Call
    // after setting the organization and application names, before any
    // QSettings. Moves a settings file from the old place if one is seen.
    static void placeInAppFolder();

    bool richTextEditor() const { return m_richTextEditor; }
    void setRichTextEditor(bool on);
    bool notifications() const { return m_notifications; }
    void setNotifications(bool on);
    bool keepRunning() const { return m_keepRunning; }
    void setKeepRunning(bool on);
    int checkMinutes() const { return m_checkMinutes; }
    void setCheckMinutes(int minutes);
    bool doNotDisturb() const { return m_doNotDisturb; }
    void setDoNotDisturb(bool on);
    QString callCamera() const { return m_callCamera; }
    void setCallCamera(const QString &camera);
    bool calendarStatus() const { return m_calendarStatus; }
    void setCalendarStatus(bool on);
    QStringList recentEmoji() const { return m_recentEmoji; }
    // Puts an emoji first in recentEmoji (at most 20 are kept)
    Q_INVOKABLE void useEmoji(const QString &glyph);

    // Running in the background is wanted: notifications on and keepRunning
    bool background() const { return m_notifications && m_keepRunning; }

signals:
    void changed();
    void recentEmojiChanged();

private:
    void store(const QString &key, const QVariant &value);

    QSettings m_settings;
    bool m_richTextEditor = false;
    bool m_notifications = true;
    bool m_keepRunning = true;
    int m_checkMinutes = 5;
    bool m_doNotDisturb = false;
    QStringList m_recentEmoji;
    QString m_callCamera;
    bool m_calendarStatus = true;
};

#endif
