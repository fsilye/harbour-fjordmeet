// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "settings.h"

namespace {
const QString RichTextEditorKey = QStringLiteral("settings/richTextEditor");
const QString NotificationsKey = QStringLiteral("settings/notifications");
const QString KeepRunningKey = QStringLiteral("settings/keepRunning");
const QString CheckMinutesKey = QStringLiteral("settings/checkMinutes");
const QString DoNotDisturbKey = QStringLiteral("settings/doNotDisturb");
}

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_richTextEditor(m_settings.value(RichTextEditorKey, false).toBool())
    , m_notifications(m_settings.value(NotificationsKey, true).toBool())
    , m_keepRunning(m_settings.value(KeepRunningKey, true).toBool())
    , m_checkMinutes(qBound(2, m_settings.value(CheckMinutesKey, 5).toInt(), 60))
    , m_doNotDisturb(m_settings.value(DoNotDisturbKey, false).toBool())
{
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
