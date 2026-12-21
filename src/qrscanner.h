// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_QRSCANNER_H
#define FJORDMEET_QRSCANNER_H

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QString>

class QVideoFrame;
class QVideoProbe;

// Looks for a QR code in what the camera sees (0.14), for logging in with
// the code Nextcloud shows. QML: QrScanner { camera: camera; running: … }.
// The frames come from the camera itself where the platform lets us
// (probing); otherwise the page hands in grabs of its viewfinder with
// scanGrab(). Reading happens in a worker thread, one picture at a time.
class QrScanner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QObject *camera READ camera WRITE setCamera NOTIFY cameraChanged)
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    // Frames arrive from the camera, so no grabs are needed
    Q_PROPERTY(bool probing READ probing NOTIFY probingChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit QrScanner(QObject *parent = nullptr);
    ~QrScanner();

    QObject *camera() const { return m_camera; }
    void setCamera(QObject *camera);
    bool running() const { return m_running; }
    void setRunning(bool running);
    bool probing() const { return m_probing; }
    bool busy() const { return m_watcher.isRunning(); }

    // A result of Item.grabToImage() from QML
    Q_INVOKABLE void scanGrab(QObject *grabResult);
    // A picture file, e.g. a screenshot of the code
    Q_INVOKABLE void scanFile(const QString &path);

signals:
    void cameraChanged();
    void runningChanged();
    void probingChanged();
    void busyChanged();
    // A code was read from the camera
    void found(const QString &text);
    // A picture file was read; text is empty when it has no code
    void fileDone(const QString &text);

private:
    void connectProbe();
    void frame(const QVideoFrame &frame);
    void start(const QImage &image, bool fromFile);
    void done();

    QPointer<QObject> m_camera;
    QVideoProbe *m_probe = nullptr;
    bool m_running = false;
    bool m_probing = false;
    bool m_fromFile = false;
    QElapsedTimer m_last;
    QFutureWatcher<QString> m_watcher;
};

#endif
