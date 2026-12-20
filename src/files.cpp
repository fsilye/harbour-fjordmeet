// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "files.h"
#include "filenames.h"
#include "account.h"
#include "ocs.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

Q_LOGGING_CATEGORY(lcFiles, "fjordmeet.files", QtInfoMsg)

namespace {
int statusOf(QNetworkReply *reply)
{
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

QString downloadsFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + QStringLiteral("/FjordMeet");
}

QString cacheFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/files");
}

QString localFile(const QString &pathOrUrl)
{
    const QUrl url(pathOrUrl);
    return url.isLocalFile() ? url.toLocalFile() : pathOrUrl;
}
}

Files *Files::s_instance = nullptr;

Files::Files(Account *account, QObject *parent)
    : QObject(parent)
    , m_account(account)
{
    s_instance = this;
}

// The user's file at path (relative to their files) on the server
QString Files::davUrl(const QString &path) const
{
    QString encoded;
    for (const QString &part : path.split(QLatin1Char('/'), QString::SkipEmptyParts))
        encoded += QLatin1Char('/') + QString::fromLatin1(QUrl::toPercentEncoding(part));
    return QStringLiteral("/remote.php/dav/files/")
            + QString::fromLatin1(QUrl::toPercentEncoding(m_account->userId())) + encoded;
}

void Files::open(const QString &fileId, const QString &path, const QString &name, qint64 size)
{
    download(fileId, path, name, size, Open);
}

void Files::save(const QString &fileId, const QString &path, const QString &name, qint64 size)
{
    download(fileId, path, name, size, Save);
}

void Files::fetch(const QString &fileId, const QString &path, const QString &name, qint64 size)
{
    download(fileId, path, name, size, Fetch);
}

void Files::download(const QString &fileId, const QString &path, const QString &name, qint64 size, Purpose purpose)
{
    if (!m_account->loggedIn() || path.isEmpty() || m_downloads.contains(fileId))
        return;
    const QString folder = purpose == Fetch ? cacheFolder() : downloadsFolder();
    QDir().mkpath(folder);
    // The same file downloaded before: use it; another file with the same name: number it
    QString target;
    for (int n = 1; n < 100; ++n) {
        const QString candidate = folder + QLatin1Char('/') + FileNames::numbered(FileNames::safe(name), n);
        const QFileInfo info(candidate);
        if (!info.exists()) {
            target = candidate;
            break;
        }
        if (size > 0 && info.size() == size) {
            const QString url = QUrl::fromLocalFile(candidate).toString();
            if (purpose == Save)
                emit saved(fileId, candidate);
            if (purpose == Open)
                QDesktopServices::openUrl(QUrl::fromLocalFile(candidate));
            emit downloaded(fileId, url, purpose == Open);
            return;
        }
    }
    if (target.isEmpty())
        return;
    QNetworkReply *reply = m_account->network()->get(m_account->apiRequest(davUrl(path)));
    m_downloads.insert(fileId, reply);
    QFile *file = new QFile(target + QStringLiteral(".part"), reply);
    if (!file->open(QIODevice::WriteOnly)) {
        reply->abort();
        m_downloads.remove(fileId);
        emit downloadFailed(fileId, file->errorString());
        return;
    }
    qCInfo(lcFiles) << "downloading" << fileId << "to" << target;
    connect(reply, &QNetworkReply::readyRead, file, [reply, file]() { file->write(reply->readAll()); });
    connect(reply, &QNetworkReply::downloadProgress, this, [this, fileId, size](qint64 received, qint64 total) {
        const qint64 all = total > 0 ? total : size;
        if (all > 0)
            emit progress(fileId, qreal(received) / all);
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, fileId, target, purpose]() {
        reply->deleteLater();
        m_downloads.remove(fileId);
        file->write(reply->readAll());
        file->close();
        const int status = statusOf(reply);
        if (status != 200) {
            QFile::remove(file->fileName());
            const QString detail = status == 0 ? reply->errorString() : QString::number(status);
            qCInfo(lcFiles) << "download" << fileId << "failed" << detail;
            emit downloadFailed(fileId, detail);
            return;
        }
        QFile::rename(file->fileName(), target);
        qCInfo(lcFiles) << "downloaded" << fileId;
        if (purpose == Save)
            emit saved(fileId, target);
        if (purpose == Open)
            QDesktopServices::openUrl(QUrl::fromLocalFile(target));
        emit downloaded(fileId, QUrl::fromLocalFile(target).toString(), purpose == Open);
    });
}

QString Files::newRecordingPath(const QString &conversationName) const
{
    QDir().mkpath(cacheFolder());
    const QString name = FileNames::safe(QStringLiteral("Talk recording from %1 (%2).ogg")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH-mm-ss")), conversationName));
    return cacheFolder() + QLatin1Char('/') + name;
}

QString Files::uploadName() const
{
    return m_hasCurrent ? QFileInfo(m_current.localPath).fileName() : QString();
}

QString Files::failedName() const
{
    return m_hasFailed ? QFileInfo(m_failed.localPath).fileName() : QString();
}

void Files::upload(const QString &token, const QString &localPath, const QString &caption, bool voiceMessage)
{
    Upload u;
    u.token = token;
    u.localPath = localFile(localPath);
    u.caption = caption;
    u.voice = voiceMessage;
    if (!QFileInfo(u.localPath).isFile()) {
        qCInfo(lcFiles) << "not a file:" << u.localPath;
        return;
    }
    m_queue.enqueue(u);
    emit uploadChanged();
    startNextUpload();
}

void Files::retryUpload()
{
    if (!m_hasFailed)
        return;
    Upload u = m_failed;
    u.remotePath.clear();
    u.nameTry = 0;
    m_hasFailed = false;
    m_failedDetail.clear();
    m_queue.prepend(u);
    emit uploadChanged();
    startNextUpload();
}

void Files::dismissFailed()
{
    m_hasFailed = false;
    m_failedDetail.clear();
    emit uploadChanged();
}

void Files::startNextUpload()
{
    if (m_hasCurrent || m_queue.isEmpty() || !m_account->loggedIn())
        return;
    m_current = m_queue.dequeue();
    m_hasCurrent = true;
    m_uploadProgress = 0;
    emit uploadChanged();
    if (m_current.shareOnly) {
        qCInfo(lcFiles) << "sharing staged" << m_current.remotePath << "to" << m_current.token;
        share();
        return;
    }
    if (!m_current.stageId.isEmpty())
        setStageState(m_current.stageId, StageUploading);
    qCInfo(lcFiles) << "uploading" << m_current.localPath << "to" << m_current.token;
    ensureFolder(1);
}

void Files::uploadFailed(const QString &detail)
{
    qCInfo(lcFiles) << "upload failed" << detail;
    if (m_current.discard || (m_current.hold && !m_current.stageId.isEmpty())) {
        // A staged file: shown in its place above the text field
        if (!m_current.discard)
            setStageState(m_current.stageId, StageFailed, detail);
        m_hasCurrent = false;
        m_upload = nullptr;
        emit uploadChanged();
        startNextUpload();
        return;
    }
    m_failed = m_current;
    m_hasFailed = true;
    m_failedDetail = detail;
    m_hasCurrent = false;
    m_upload = nullptr;
    emit uploadChanged();
    startNextUpload();
}

void Files::uploadDone()
{
    const QString token = m_current.token;
    // Recordings were made for this upload only
    if (m_current.voice)
        QFile::remove(m_current.localPath);
    m_hasCurrent = false;
    m_upload = nullptr;
    emit uploadChanged();
    emit uploaded(token);
    startNextUpload();
}

// MKCOL each part of the Talk folder; 405 means it is there already
void Files::ensureFolder(int depth)
{
    const QStringList parts = m_account->attachmentsFolder().split(QLatin1Char('/'), QString::SkipEmptyParts);
    if (depth > parts.size()) {
        findFreeName();
        return;
    }
    const QString folder = QLatin1Char('/') + QStringList(parts.mid(0, depth)).join(QLatin1Char('/'));
    m_upload = m_account->network()->sendCustomRequest(m_account->apiRequest(davUrl(folder)), "MKCOL");
    QNetworkReply *reply = m_upload;
    connect(reply, &QNetworkReply::finished, this, [this, reply, depth]() {
        reply->deleteLater();
        const int status = statusOf(reply);
        if (status == 201 || status == 405)
            ensureFolder(depth + 1);
        else
            uploadFailed(status == 0 ? reply->errorString() : QString::number(status));
    });
}

// A name not yet in the Talk folder: HEAD until 404
void Files::findFreeName()
{
    ++m_current.nameTry;
    if (m_current.nameTry > 50) {
        uploadFailed(QStringLiteral("name"));
        return;
    }
    QString folder = m_account->attachmentsFolder();
    while (folder.endsWith(QLatin1Char('/')))
        folder.chop(1);
    m_current.remotePath = folder + QLatin1Char('/')
            + FileNames::numbered(FileNames::safe(QFileInfo(m_current.localPath).fileName()), m_current.nameTry);
    m_upload = m_account->network()->head(m_account->apiRequest(davUrl(m_current.remotePath)));
    QNetworkReply *reply = m_upload;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const int status = statusOf(reply);
        if (status == 404)
            put();
        else if (status == 200)
            findFreeName();
        else
            uploadFailed(status == 0 ? reply->errorString() : QString::number(status));
    });
}

void Files::put()
{
    m_uploadFile = new QFile(m_current.localPath, this);
    if (!m_uploadFile->open(QIODevice::ReadOnly)) {
        const QString error = m_uploadFile->errorString();
        delete m_uploadFile;
        m_uploadFile = nullptr;
        uploadFailed(error);
        return;
    }
    QNetworkRequest request = m_account->apiRequest(davUrl(m_current.remotePath));
    request.setHeader(QNetworkRequest::ContentLengthHeader, m_uploadFile->size());
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    m_upload = m_account->network()->put(request, m_uploadFile);
    m_uploadFile->setParent(m_upload);
    QNetworkReply *reply = m_upload;
    connect(reply, &QNetworkReply::uploadProgress, this, [this](qint64 sent, qint64 total) {
        if (total > 0) {
            m_uploadProgress = qreal(sent) / total;
            emit uploadChanged();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_uploadFile = nullptr;
        const int status = statusOf(reply);
        if ((status == 201 || status == 204) && m_current.hold) {
            // Staged: uploaded, shared when the user sends
            const int i = findStaged(m_current.stageId);
            if (m_current.discard || i < 0) {
                // Taken back meanwhile
                QNetworkReply *gone = m_account->network()->sendCustomRequest(
                            m_account->apiRequest(davUrl(m_current.remotePath)), "DELETE");
                connect(gone, &QNetworkReply::finished, gone, &QObject::deleteLater);
            } else {
                m_staged[i].upload = m_current;
                setStageState(m_current.stageId, StageReady);
            }
            qCInfo(lcFiles) << "staged" << m_current.remotePath;
            m_hasCurrent = false;
            m_upload = nullptr;
            emit uploadChanged();
            startNextUpload();
        } else if (status == 201 || status == 204)
            share();
        else
            uploadFailed(status == 0 ? reply->errorString() : QString::number(status));
    });
}

// Shares the uploaded file to the conversation: the server posts it as a message
void Files::share()
{
    QJsonObject meta;
    if (m_current.voice)
        meta.insert(QStringLiteral("messageType"), QStringLiteral("voice-message"));
    if (!m_current.caption.trimmed().isEmpty())
        meta.insert(QStringLiteral("caption"), m_current.caption.trimmed());
    const QString referenceId = QString::fromLatin1(QCryptographicHash::hash(
            QUuid::createUuid().toByteArray(), QCryptographicHash::Sha256).toHex());
    QByteArray body = "shareType=10&shareWith=" + QUrl::toPercentEncoding(m_current.token)
            + "&path=" + QUrl::toPercentEncoding(m_current.remotePath)
            + "&referenceId=" + referenceId.toLatin1();
    if (!meta.isEmpty())
        body += "&talkMetaData=" + QUrl::toPercentEncoding(
                    QString::fromUtf8(QJsonDocument(meta).toJson(QJsonDocument::Compact)));
    QNetworkRequest request = m_account->apiRequest(
            QStringLiteral("/ocs/v2.php/apps/files_sharing/api/v1/shares?format=json"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    m_upload = m_account->network()->post(request, body);
    QNetworkReply *reply = m_upload;
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const int status = statusOf(reply);
        if (status == 200) {
            qCInfo(lcFiles) << "shared" << m_current.remotePath << "to" << m_current.token;
            uploadDone();
        } else {
            uploadFailed(status == 0 ? reply->errorString() : QString::number(status));
        }
    });
}

void Files::forwardFile(const QString &token, const QString &path, const QString &caption)
{
    if (token.isEmpty() || path.isEmpty())
        return;
    QVariantMap params;
    params.insert(QStringLiteral("shareType"), 10);
    params.insert(QStringLiteral("shareWith"), token);
    params.insert(QStringLiteral("path"), path.startsWith(QLatin1Char('/')) ? path : QLatin1Char('/') + path);
    params.insert(QStringLiteral("referenceId"), QString::fromLatin1(QCryptographicHash::hash(
            QUuid::createUuid().toByteArray(), QCryptographicHash::Sha256).toHex()));
    if (!caption.trimmed().isEmpty()) {
        QJsonObject meta;
        meta.insert(QStringLiteral("caption"), caption.trimmed());
        params.insert(QStringLiteral("talkMetaData"),
                      QString::fromUtf8(QJsonDocument(meta).toJson(QJsonDocument::Compact)));
    }
    Ocs::send(this, "POST", QStringLiteral("/ocs/v2.php/apps/files_sharing/api/v1/shares"), params,
              [this, token, path](int status, const QJsonValue &, const QString &detail) {
        if (Ocs::ok(status)) {
            qCInfo(lcFiles) << "forwarded" << path << "to" << token;
            emit forwarded(token);
        } else {
            qCInfo(lcFiles) << "forwarding" << path << "failed" << status << detail;
            emit forwardFailed(detail);
        }
    });
}

// Staged files (0.11.3) -----------------------------------------------------

QString Files::stage(const QString &token, const QString &localPath)
{
    Upload u;
    u.token = token;
    u.localPath = localFile(localPath);
    if (!QFileInfo(u.localPath).isFile()) {
        qCInfo(lcFiles) << "not a file:" << u.localPath;
        return QString();
    }
    u.stageId = QStringLiteral("s%1").arg(++m_stageSeq);
    u.hold = true;
    Staged staged;
    staged.id = u.stageId;
    staged.upload = u;
    m_staged << staged;
    emit stagedChanged();
    m_queue.enqueue(u);
    emit uploadChanged();
    startNextUpload();
    return u.stageId;
}

int Files::findStaged(const QString &id) const
{
    for (int i = 0; i < m_staged.size(); ++i) {
        if (m_staged.at(i).id == id)
            return i;
    }
    return -1;
}

void Files::setStageState(const QString &id, StageState state, const QString &detail)
{
    const int i = findStaged(id);
    if (i < 0)
        return;
    m_staged[i].state = state;
    m_staged[i].detail = detail;
    emit stagedChanged();
}

bool Files::uploadStaged() const
{
    return m_hasCurrent && (m_current.hold || m_current.discard);
}

int Files::stagedCount(const QString &token) const
{
    int n = 0;
    for (const Staged &staged : m_staged)
        n += staged.upload.token == token ? 1 : 0;
    return n;
}

QVariantList Files::staged() const
{
    static const QStringList states = { QStringLiteral("waiting"), QStringLiteral("uploading"),
                                        QStringLiteral("ready"), QStringLiteral("failed") };
    QVariantList list;
    for (const Staged &staged : m_staged) {
        const QFileInfo info(staged.upload.localPath);
        const QString suffix = info.suffix().toLower();
        QVariantMap item;
        item.insert(QStringLiteral("id"), staged.id);
        item.insert(QStringLiteral("token"), staged.upload.token);
        item.insert(QStringLiteral("name"), info.fileName());
        item.insert(QStringLiteral("url"), QUrl::fromLocalFile(staged.upload.localPath).toString());
        item.insert(QStringLiteral("image"), QStringList({ QStringLiteral("jpg"), QStringLiteral("jpeg"),
                QStringLiteral("png"), QStringLiteral("gif"), QStringLiteral("webp"), QStringLiteral("bmp") })
                .contains(suffix));
        item.insert(QStringLiteral("state"), states.value(staged.state));
        item.insert(QStringLiteral("progress"), staged.state == StageUploading ? m_uploadProgress : 0.0);
        item.insert(QStringLiteral("detail"), staged.detail);
        list << item;
    }
    return list;
}

bool Files::sendStaged(const QString &token, const QString &caption)
{
    bool any = false;
    bool captionGiven = false;
    for (int i = 0; i < m_staged.size();) {
        Staged &staged = m_staged[i];
        if (staged.upload.token != token || staged.state == StageFailed) {
            ++i;
            continue;
        }
        any = true;
        const QString text = captionGiven ? QString() : caption;
        captionGiven = true;
        if (staged.state == StageReady) {
            Upload u = staged.upload;
            u.hold = false;
            u.shareOnly = true;
            u.caption = text;
            u.stageId.clear();
            m_queue.enqueue(u);
        } else if (m_hasCurrent && m_current.stageId == staged.id) {
            m_current.hold = false;
            m_current.caption = text;
            m_current.stageId.clear();
        } else {
            for (Upload &queued : m_queue) {
                if (queued.stageId == staged.id) {
                    queued.hold = false;
                    queued.caption = text;
                    queued.stageId.clear();
                }
            }
        }
        m_staged.removeAt(i);
    }
    if (any) {
        emit stagedChanged();
        emit uploadChanged();
        startNextUpload();
    }
    return any;
}

void Files::unstage(const QString &id)
{
    const int i = findStaged(id);
    if (i < 0)
        return;
    const Staged staged = m_staged.takeAt(i);
    emit stagedChanged();
    if (staged.state == StageReady && !staged.upload.remotePath.isEmpty()) {
        // Uploaded but never shared: take it out of the Talk folder again
        QNetworkReply *reply = m_account->network()->sendCustomRequest(
                    m_account->apiRequest(davUrl(staged.upload.remotePath)), "DELETE");
        connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    } else if (m_hasCurrent && m_current.stageId == id) {
        m_current.discard = true;
        if (m_upload)
            m_upload->abort();
    } else {
        for (int q = 0; q < m_queue.size(); ++q) {
            if (m_queue.at(q).stageId == id) {
                m_queue.removeAt(q);
                break;
            }
        }
        emit uploadChanged();
    }
}

void Files::retryStaged(const QString &id)
{
    const int i = findStaged(id);
    if (i < 0 || m_staged.at(i).state != StageFailed)
        return;
    Upload u = m_staged.at(i).upload;
    u.remotePath.clear();
    u.nameTry = 0;
    m_staged[i].upload = u;
    setStageState(id, StageWaiting);
    m_queue.enqueue(u);
    emit uploadChanged();
    startNextUpload();
}
