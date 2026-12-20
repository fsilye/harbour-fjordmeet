// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "secretstore.h"

#include <Secrets/secretmanager.h>
#include <Secrets/createcollectionrequest.h>
#include <Secrets/storesecretrequest.h>
#include <Secrets/storedsecretrequest.h>
#include <Secrets/deletesecretrequest.h>
#include <Secrets/secret.h>
#include <Secrets/result.h>

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

using namespace Sailfish::Secrets;

namespace {
const QString CollectionName = QStringLiteral("fjordmeet");
const QString SecretName = QStringLiteral("apppassword");

Secret::Identifier identifier()
{
    return Secret::Identifier(SecretName, CollectionName,
                              SecretManager::DefaultEncryptedStoragePluginName);
}

QString describe(const Result &result)
{
    return result.errorMessage().isEmpty()
            ? QStringLiteral("error %1").arg(int(result.errorCode()))
            : result.errorMessage();
}
}

SecretStore::SecretStore(QObject *parent)
    : QObject(parent)
    , m_manager(new SecretManager(this))
{
}

void SecretStore::watch(Request *request, std::function<void()> finished)
{
    connect(request, &Request::statusChanged, this, [request, finished]() {
        if (request->status() == Request::Finished) {
            finished();
            request->deleteLater();
        }
    });
    request->startRequest();
}

void SecretStore::ensureCollection(Done done)
{
    if (m_collectionReady) {
        done(true, QString());
        return;
    }
    CreateCollectionRequest *request = new CreateCollectionRequest(this);
    request->setManager(m_manager);
    request->setCollectionName(CollectionName);
    request->setCollectionLockType(CreateCollectionRequest::DeviceLock);
    request->setDeviceLockUnlockSemantic(SecretManager::DeviceLockKeepUnlocked);
    request->setAccessControlMode(SecretManager::OwnerOnlyMode);
    request->setUserInteractionMode(SecretManager::PreventInteraction);
    request->setStoragePluginName(SecretManager::DefaultEncryptedStoragePluginName);
    request->setEncryptionPluginName(SecretManager::DefaultEncryptedStoragePluginName);
    request->setAuthenticationPluginName(SecretManager::DefaultAuthenticationPluginName);
    watch(request, [this, request, done]() {
        const Result result = request->result();
        if (result.code() == Result::Succeeded
                || result.errorCode() == Result::CollectionAlreadyExistsError) {
            m_collectionReady = true;
            done(true, QString());
        } else {
            done(false, describe(result));
        }
    });
}

QString SecretStore::filePath()
{
    // ~/.config/io.github.fsilye/harbour-fjordmeet/login
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + QStringLiteral("/login");
}

bool SecretStore::inFile() const
{
    return QFileInfo::exists(filePath());
}

bool SecretStore::writeFile(const QByteArray &data, QString *error)
{
    QDir().mkpath(QFileInfo(filePath()).absolutePath());
    QSaveFile file(filePath());
    if (!file.open(QIODevice::WriteOnly)) {
        *error = file.errorString();
        return false;
    }
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    file.write(data);
    if (!file.commit()) {
        *error = file.errorString();
        return false;
    }
    QFile::setPermissions(filePath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return true;
}

void SecretStore::removeFile()
{
    QFile::remove(filePath());
}

void SecretStore::store(const QByteArray &data, Done done)
{
    storeInSecrets(data, [data, done](bool ok, const QString &error) {
        if (ok) {
            removeFile();
            done(true, QString());
            return;
        }
        qInfo() << "secrets: could not store the app password (" << error << "); using the file";
        QString fileError;
        if (writeFile(data, &fileError))
            done(true, QString());
        else
            done(false, error + QStringLiteral("; ") + fileError);
    });
}

void SecretStore::storeInSecrets(const QByteArray &data, Done done)
{
    ensureCollection([this, data, done](bool ok, const QString &error) {
        if (!ok) {
            done(false, error);
            return;
        }
        // Secrets cannot overwrite: remove a password left from an earlier
        // login first (whether there was one or not does not matter)
        remove([this, data, done](bool, const QString &) {
            Secret secret(identifier());
            secret.setData(data);
            StoreSecretRequest *request = new StoreSecretRequest(this);
            request->setManager(m_manager);
            request->setSecretStorageType(StoreSecretRequest::CollectionSecret);
            request->setUserInteractionMode(SecretManager::PreventInteraction);
            request->setSecret(secret);
            watch(request, [request, done]() {
                const Result result = request->result();
                done(result.code() == Result::Succeeded, describe(result));
            });
        });
    });
}

void SecretStore::load(Loaded loaded)
{
    QFile file(filePath());
    if (file.open(QIODevice::ReadOnly)) {
        const QByteArray data = file.readAll();
        if (!data.isEmpty()) {
            loaded(true, data, QString());
            return;
        }
    }
    StoredSecretRequest *request = new StoredSecretRequest(this);
    request->setManager(m_manager);
    request->setUserInteractionMode(SecretManager::PreventInteraction);
    request->setIdentifier(identifier());
    watch(request, [request, loaded]() {
        const Result result = request->result();
        if (result.code() == Result::Succeeded)
            loaded(true, request->secret().data(), QString());
        else
            loaded(false, QByteArray(), describe(result));
    });
}

void SecretStore::remove(Done done)
{
    removeFile();
    DeleteSecretRequest *request = new DeleteSecretRequest(this);
    request->setManager(m_manager);
    request->setUserInteractionMode(SecretManager::PreventInteraction);
    request->setIdentifier(identifier());
    watch(request, [request, done]() {
        const Result result = request->result();
        done(result.code() == Result::Succeeded, describe(result));
    });
}
