// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_SECRETSTORE_H
#define FJORDMEET_SECRETSTORE_H

#include <QObject>
#include <QString>
#include <functional>

namespace Sailfish { namespace Secrets { class SecretManager; class Request; } }

// Keeps the app password in Sailfish Secrets: an encrypted collection that
// only FjordMeet can open, unlocked together with the phone. When Secrets
// refuses to store it (0.11.2: it did on the user's phone, so no login
// could be finished), the password goes in a file only the user can read
// (0600) in the app's config folder, which Sailjail keeps other apps out
// of; not encrypted. A password in that file is used first when loading.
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
    // The password is in the file, not in Secrets
    bool inFile() const;

private:
    void ensureCollection(Done done);
    void storeInSecrets(const QByteArray &data, Done done);
    static QString filePath();
    static bool writeFile(const QByteArray &data, QString *error);
    static void removeFile();
    void watch(Sailfish::Secrets::Request *request, std::function<void()> finished);

    Sailfish::Secrets::SecretManager *m_manager;
    bool m_collectionReady = false;
};

#endif
