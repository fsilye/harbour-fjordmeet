// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_SECRETSTORE_H
#define FJORDMEET_SECRETSTORE_H

#include <QObject>
#include <QString>
#include <functional>

namespace Sailfish { namespace Secrets { class SecretManager; class Request; } }

// Keeps the app password in Sailfish Secrets: an encrypted collection that
// only FjordMeet can open, unlocked together with the phone.
// All calls are asynchronous; the callback gets ok and an error text.
class SecretStore : public QObject
{
    Q_OBJECT
public:
    typedef std::function<void(bool ok, const QString &error)> Done;
    typedef std::function<void(bool ok, const QByteArray &data, const QString &error)> Loaded;

    explicit SecretStore(QObject *parent = nullptr);

    void store(const QByteArray &data, Done done);
    void load(Loaded loaded);
    void remove(Done done);

private:
    void ensureCollection(Done done);
    void watch(Sailfish::Secrets::Request *request, std::function<void()> finished);

    Sailfish::Secrets::SecretManager *m_manager;
    bool m_collectionReady = false;
};

#endif
