// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QStandardPaths>

namespace {
const QString RichTextEditorKey = QStringLiteral("settings/richTextEditor");
const QString NotificationsKey = QStringLiteral("settings/notifications");
const QString KeepRunningKey = QStringLiteral("settings/keepRunning");
const QString CheckMinutesKey = QStringLiteral("settings/checkMinutes");
const QString DoNotDisturbKey = QStringLiteral("settings/doNotDisturb");
const QString CallCameraKey = QStringLiteral("settings/callCamera");
const QString CalendarStatusKey = QStringLiteral("settings/calendarStatus");
const QString RecentEmojiKey = QStringLiteral("settings/recentEmoji");
}

void Settings::placeInAppFolder()
{
    // ~/.config/io.github.fsilye/harbour-fjordmeet
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(folder);
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, folder);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, folder);
    const QString file = QSettings().fileName();
    QDir().mkpath(QFileInfo(file).absolutePath());
    // Seen only when the app runs without Sailjail (e.g. from the terminal)
    const QString old = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
            + QLatin1Char('/') + QCoreApplication::organizationName()
            + QLatin1Char('/') + QCoreApplication::applicationName() + QStringLiteral(".conf");
    if (!QFileInfo::exists(file) && QFileInfo::exists(old)) {
        const bool moved = QFile::copy(old, file);
        qInfo() << "settings: moved from" << old << (moved ? "ok" : "failed");
    }
    qInfo() << "settings:" << file << (QFileInfo::exists(file) ? "exists" : "new");
}

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_richTextEditor(m_settings.value(RichTextEditorKey, false).toBool())
    , m_notifications(m_settings.value(NotificationsKey, true).toBool())
    , m_keepRunning(m_settings.value(KeepRunningKey, true).toBool())
    , m_checkMinutes(qBound(2, m_settings.value(CheckMinutesKey, 5).toInt(), 60))
    , m_doNotDisturb(m_settings.value(DoNotDisturbKey, false).toBool())
    , m_recentEmoji(m_settings.value(RecentEmojiKey).toStringList())
    , m_callCamera(m_settings.value(CallCameraKey).toString() == QLatin1String("rear")
                   ? QStringLiteral("rear") : QStringLiteral("front"))
    , m_calendarStatus(m_settings.value(CalendarStatusKey, true).toBool())
{
}

void Settings::setCalendarStatus(bool on)
{
    if (on != m_calendarStatus)
        store(CalendarStatusKey, m_calendarStatus = on);
}

void Settings::setCallCamera(const QString &camera)
{
    const QString value = camera == QLatin1String("rear") ? QStringLiteral("rear") : QStringLiteral("front");
    if (value != m_callCamera)
        store(CallCameraKey, m_callCamera = value);
}

void Settings::useEmoji(const QString &glyph)
{
    if (glyph.isEmpty())
        return;
    m_recentEmoji.removeAll(glyph);
    m_recentEmoji.prepend(glyph);
    while (m_recentEmoji.size() > 20)
        m_recentEmoji.removeLast();
    m_settings.setValue(RecentEmojiKey, m_recentEmoji);
    m_settings.sync();
    emit recentEmojiChanged();
}

void Settings::store(const QString &key, const QVariant &value)
{
    m_settings.setValue(key, value);
    m_settings.sync();
    emit changed();
}

void Settings::setRichTextEditor(bool on)
{
    if (on != m_richTextEditor)
        store(RichTextEditorKey, m_richTextEditor = on);
}

void Settings::setNotifications(bool on)
{
    if (on != m_notifications)
        store(NotificationsKey, m_notifications = on);
}

void Settings::setKeepRunning(bool on)
{
    if (on != m_keepRunning)
        store(KeepRunningKey, m_keepRunning = on);
}

void Settings::setCheckMinutes(int minutes)
{
    minutes = qBound(2, minutes, 60);
    if (minutes != m_checkMinutes)
        store(CheckMinutesKey, m_checkMinutes = minutes);
}

void Settings::setDoNotDisturb(bool on)
{
    if (on != m_doNotDisturb)
        store(DoNotDisturbKey, m_doNotDisturb = on);
}
