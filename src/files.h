// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_FILES_H
#define FJORDMEET_FILES_H

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QQueue>
#include <QStringList>
#include <QVariantList>

class Account;
class QFile;
#include <QNetworkReply>

// Files in conversations (0.7), through the server's WebDAV and sharing:
//  - open(): download a shared file to Downloads/FjordMeet and open it
//  - save(): download it to Downloads/FjordMeet only
//  - fetch(): download it to the cache (voice messages to play)
//  - upload(): put a file from the phone into the user's Talk folder and
//    share it to the conversation, as Talk itself does; one at a time
// Log category fjordmeet.files.
class Files : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool uploading READ uploading NOTIFY uploadChanged)
    Q_PROPERTY(QString uploadName READ uploadName NOTIFY uploadChanged)
    Q_PROPERTY(qreal uploadProgress READ uploadProgress NOTIFY uploadChanged)
    Q_PROPERTY(int uploadsWaiting READ uploadsWaiting NOTIFY uploadChanged)
    // The last upload that failed: its file name and why, until retry or dismiss
    Q_PROPERTY(QString failedName READ failedName NOTIFY uploadChanged)
    Q_PROPERTY(QString failedDetail READ failedDetail NOTIFY uploadChanged)
    // Files chosen in a chat (0.11.3): uploaded at once, shared only when
    // the user sends, with the text as caption. [{id, token, name, url,
    // image, state ("waiting", "uploading", "ready", "failed"), progress,
    // detail}]
    Q_PROPERTY(QVariantList staged READ staged NOTIFY stagedChanged)
    // The upload going on is a staged file (shown with it, not as "Sending")
    Q_PROPERTY(bool uploadStaged READ uploadStaged NOTIFY uploadChanged)

public:
    explicit Files(Account *account, QObject *parent = nullptr);
    static Files *instance() { return s_instance; }

    bool uploading() const { return m_upload != nullptr; }
    QString uploadName() const;
    qreal uploadProgress() const { return m_uploadProgress; }
    int uploadsWaiting() const { return m_queue.size(); }
    QString failedName() const;
    QString failedDetail() const { return m_failedDetail; }
    QVariantList staged() const;
    bool uploadStaged() const;

    Q_INVOKABLE void open(const QString &fileId, const QString &path, const QString &name, qint64 size);
    Q_INVOKABLE void save(const QString &fileId, const QString &path, const QString &name, qint64 size);
    Q_INVOKABLE void fetch(const QString &fileId, const QString &path, const QString &name, qint64 size);
    Q_INVOKABLE bool isDownloading(const QString &fileId) const { return m_downloads.contains(fileId); }

    // localPath: a file on the phone (a path or a file:// URL)
    Q_INVOKABLE void upload(const QString &token, const QString &localPath,
                            const QString &caption = QString(), bool voiceMessage = false);
    // Forwarding (0.10): shares a file the user can already reach (path in
    // the user's files, as the message gives it) to another conversation
    Q_INVOKABLE void forwardFile(const QString &token, const QString &path, const QString &caption = QString());
    // Chosen to send with the next message (0.11.3): uploads now, shares at
    // sendStaged(). Returns the staged file's id.
    Q_INVOKABLE QString stage(const QString &token, const QString &localPath);
    // Shares the conversation's staged files; the first gets caption
    // (pass "" when the server has no captions). False when none was staged.
    Q_INVOKABLE bool sendStaged(const QString &token, const QString &caption);
    // Takes a staged file back (deletes what was uploaded of it)
    Q_INVOKABLE void unstage(const QString &id);
    Q_INVOKABLE void retryStaged(const QString &id);
    Q_INVOKABLE int stagedCount(const QString &token) const;
    Q_INVOKABLE void retryUpload();
    Q_INVOKABLE void dismissFailed();

    // "Talk recording from 2026-12-20 12-30-05 (Prosjekt).ogg" in the cache
    Q_INVOKABLE QString newRecordingPath(const QString &conversationName) const;

signals:
    void progress(const QString &fileId, qreal fraction);
    // localUrl: file:// URL of the downloaded file
    void downloaded(const QString &fileId, const QString &localUrl, bool opened);
    void downloadFailed(const QString &fileId, const QString &detail);
    void saved(const QString &fileId, const QString &localPath);
    void uploadChanged();
    void uploaded(const QString &token);
    void forwarded(const QString &token);
    void forwardFailed(const QString &detail);
    void stagedChanged();

private:
    enum Purpose { Open, Save, Fetch };
    struct Upload {
        QString token;
        QString localPath;
        QString caption;
        bool voice = false;
        QString remotePath;   // "/Talk/name.jpg" once a free name is found
        int nameTry = 0;
        QString stageId;      // staged (0.11.3): wait for sendStaged() before sharing
        bool hold = false;    // do not share after uploading
        bool shareOnly = false;   // uploaded already: only share
        bool discard = false;     // taken back while uploading
    };
    enum StageState { StageWaiting, StageUploading, StageReady, StageFailed };
    struct Staged {
        QString id;
        Upload upload;
        StageState state = StageWaiting;
        QString detail;
    };
    int findStaged(const QString &id) const;
    void setStageState(const QString &id, StageState state, const QString &detail = QString());

    void download(const QString &fileId, const QString &path, const QString &name, qint64 size, Purpose purpose);
    QString davUrl(const QString &path) const;
    void startNextUpload();
    void ensureFolder(int depth);
    void findFreeName();
    void put();
    void share();
    void uploadFailed(const QString &detail);
    void uploadDone();

    static Files *s_instance;
    Account *m_account;
    QHash<QString, QPointer<QNetworkReply>> m_downloads;
    QQueue<Upload> m_queue;
    Upload m_current;
    bool m_hasCurrent = false;
    QPointer<QNetworkReply> m_upload;
    QFile *m_uploadFile = nullptr;
    qreal m_uploadProgress = 0;
    Upload m_failed;
    bool m_hasFailed = false;
    QString m_failedDetail;
    QList<Staged> m_staged;
    int m_stageSeq = 0;
};

#endif
