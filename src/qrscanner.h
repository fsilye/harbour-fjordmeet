// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_QRSCANNER_H
#define FJORDMEET_QRSCANNER_H

#include <QFutureWatcher>
#include <QImage>
#include <QObject>
#include <QString>

class QQuickItem;

// Looks for a QR code in what the camera shows (0.14), for logging in with
// the code Nextcloud shows. The page calls scanItem() a few times a second
// with the item over the viewfinder where the code is to be: the window is
// grabbed (on Sailfish the camera's own frames are not readable in memory)
// and the part under the item is read in a worker thread.
class QrScanner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // How many pictures have been read, to show that scanning goes on
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    explicit QrScanner(QObject *parent = nullptr);
    ~QrScanner();

    bool busy() const { return m_watcher.isRunning(); }
    int count() const { return m_count; }

    // Reads the part of the window under item (0.14.1)
    Q_INVOKABLE void scanItem(QQuickItem *item);
    // A picture file, e.g. a screenshot of the code
    Q_INVOKABLE void scanFile(const QString &path);
    // Saves the last picture read to Downloads, for troubleshooting;
    // returns its path, or an empty string
    Q_INVOKABLE QString saveLastPicture() const;

signals:
    void busyChanged();
    void countChanged();
    // A code was read from the camera
    void found(const QString &text);
    // A picture file was read; text is empty when it has no code
    void fileDone(const QString &text);

private:
    void start(const QImage &image, bool fromFile);
    void done();

    bool m_fromFile = false;
    int m_count = 0;
    QImage m_last;
    QFutureWatcher<QString> m_watcher;
};

#endif
