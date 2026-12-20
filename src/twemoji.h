// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
// First written by the same author for Tooter and PixelFish (GPL-3.0-or-later);
// changed for FjordMeet: it also downloads the emoji picker's names and
// search words, so that nothing under another licence is in the package.

#ifndef FJORDMEET_TWEMOJI_H
#define FJORDMEET_TWEMOJI_H

#include <QByteArray>
#include <QHash>
#include <QImage>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QPair>
#include <QQuickImageProvider>
#include <QUrl>

class QFile;
class QNetworkAccessManager;
class QNetworkReply;

/*
 * Emoji pictures (0.12.1): nothing is in the package. When the user turns
 * emoji on in Settings, this downloads
 *   - the Twemoji release (graphics by Twitter, Inc and other contributors,
 *     jdecked/twemoji, CC-BY 4.0): its 72x72 pictures are kept in one pack
 *     file with an index;
 *   - Unicode's emoji-test.txt (groups and English names) and the CLDR
 *     annotations in Norwegian and English (search words), both under the
 *     Unicode License v3: the emoji picker's list is made from them.
 * Each download must have the expected SHA-256. Everything lives in
 * ~/.local/share/<org>/<app>/twemoji and is deleted when emoji are turned
 * off. Pictures reach QML as image://twemoji/<code>@<size>.
 *
 * Context property "twemoji".
 */
class TwemojiManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool installed READ installed NOTIFY installedChanged)
    // Goes up each time the pictures change, for qml/js/twemoji.js
    Q_PROPERTY(int generation READ generation NOTIFY installedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(qreal progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(qint64 size READ size NOTIFY installedChanged)

public:
    struct Source {
        QUrl url;
        QByteArray sha256;   // hex; empty: not checked (tests)
        qint64 expectedSize; // for the progress when the server does not tell
    };

    // sources: what to download, in the order twemoji, emoji-test.txt,
    // Norwegian and English annotations (tests use local copies)
    explicit TwemojiManager(QObject *parent = nullptr, const QList<Source> &sources = QList<Source>(),
                            const QString &folder = QString());
    ~TwemojiManager();

    bool installed() const;
    int generation() const { return m_generation; }
    bool busy() const { return m_busy; }
    qreal progress() const { return m_progress; }
    QString error() const { return m_error; }
    QString version() const;
    qint64 size() const;

    // Downloads and installs the pictures and the picker's list
    Q_INVOKABLE void install();
    // Stops a download
    Q_INVOKABLE void cancel();
    // Deletes everything
    Q_INVOKABLE void remove();

    // The codes of the pictures ("1f600 1f469-200d-1f4bb ..."), "" when
    // not installed
    Q_INVOKABLE QString codes() const;
    // The emoji picker's list: "glyph<TAB>group<TAB>words|words" per line,
    // groups 0-8 as in emoji-test.txt; "" when not installed
    Q_INVOKABLE QString pickerData() const;

    // The picture of an emoji, e.g. "1f600", or a null image. Thread safe.
    QImage image(const QString &code);

    // Makes the picker's list from the downloads (public for the tests)
    static QByteArray buildPicker(const QByteArray &emojiTest, const QByteArray &norwegian,
                                  const QByteArray &english, int *count);

signals:
    void installedChanged();
    void busyChanged();
    void progressChanged();
    void errorChanged();

private:
    void load();
    void unload();
    void next();
    void downloaded();
    void unpacked();
    void fail(const QString &error);
    void setBusy(bool busy);
    void setProgress(qreal progress);
    void setError(const QString &error);

    QList<Source> m_sources;
    QString m_folder;
    QNetworkAccessManager *m_network;
    QNetworkReply *m_reply = nullptr;
    QList<QByteArray> m_downloads;
    qint64 m_doneBytes = 0;
    qint64 m_totalBytes = 0;
    bool m_busy = false;
    qreal m_progress = 0;
    QString m_error;
    int m_generation = 0;

    mutable QMutex m_mutex;
    QFile *m_pack = nullptr;
    const uchar *m_data = nullptr;
    QHash<QString, QPair<qint64, qint64> > m_index;
};

class TwemojiProvider : public QQuickImageProvider
{
public:
    explicit TwemojiProvider(TwemojiManager *manager);
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    TwemojiManager *m_manager;
};

#endif
