// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ringer.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDebug>
#include <QVariantMap>

namespace {
const QString Service = QStringLiteral("com.nokia.NonGraphicFeedback1.Backend");
const QString Path = QStringLiteral("/com/nokia/NonGraphicFeedback1");
const QString Interface = QStringLiteral("com.nokia.NonGraphicFeedback1");
}

Ringer::Ringer(QObject *parent)
    : QObject(parent)
{
}

Ringer::~Ringer()
{
    stop();
}

void Ringer::start()
{
    if (m_id != 0)
        return;
    QDBusMessage play = QDBusMessage::createMethodCall(Service, Path, Interface, QStringLiteral("Play"));
    play << QStringLiteral("voip_ringtone") << QVariantMap();
    // Asked without waiting; a stop() before the answer stops it when it comes
    m_id = quint32(-1);
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(
                QDBusConnection::systemBus().asyncCall(play), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        QDBusPendingReply<quint32> reply = *w;
        if (reply.isError()) {
            qInfo() << "ringer: ngfd refused:" << reply.error().message();
            if (m_id == quint32(-1))
                m_id = 0;
            return;
        }
        if (m_id == quint32(-1)) {
            m_id = reply.value();
        } else {
            // Stopped meanwhile
            QDBusMessage stopCall = QDBusMessage::createMethodCall(Service, Path, Interface, QStringLiteral("Stop"));
            stopCall << reply.value();
            QDBusConnection::systemBus().asyncCall(stopCall);
        }
    });
}

void Ringer::stop()
{
    if (m_id == 0)
        return;
    if (m_id != quint32(-1)) {
        QDBusMessage stopCall = QDBusMessage::createMethodCall(Service, Path, Interface, QStringLiteral("Stop"));
        stopCall << m_id;
        QDBusConnection::systemBus().asyncCall(stopCall);
    }
    m_id = 0;
}
