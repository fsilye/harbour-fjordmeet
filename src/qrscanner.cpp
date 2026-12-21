// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "qrscanner.h"
#include "qrdecoder.h"

#include <QCamera>
#include <QImageReader>
#include <QLoggingCategory>
#include <QMediaObject>
#include <QVideoFrame>
#include <QVideoProbe>
#include <QtConcurrent>

Q_LOGGING_CATEGORY(lcScanner, "fjordmeet.qr")

namespace {

// At most this often a frame is read (milliseconds)
const int FrameInterval = 250;

// The brightness of a camera frame as a grey picture; null if the frame
// is in a format that cannot be read in memory
QImage greyOf(const QVideoFrame &source)
{
    QVideoFrame frame(source);
    if (!frame.isValid() || !frame.map(QAbstractVideoBuffer::ReadOnly))
        return QImage();
    const int w = frame.width(), h = frame.height();
    const uchar *bits = frame.bits();
    const int stride = frame.bytesPerLine();
    QImage image;
    switch (frame.pixelFormat()) {
    case QVideoFrame::Format_NV12:
    case QVideoFrame::Format_NV21:
    case QVideoFrame::Format_YUV420P:
    case QVideoFrame::Format_YV12:
    case QVideoFrame::Format_IMC1:
    case QVideoFrame::Format_IMC2:
    case QVideoFrame::Format_IMC3:
    case QVideoFrame::Format_IMC4:
    case QVideoFrame::Format_Y8:
        // The first plane is the brightness
        image = QImage(w, h, QImage::Format_Grayscale8);
        for (int y = 0; y < h; ++y)
            memcpy(image.scanLine(y), bits + y * stride, size_t(w));
        break;
    case QVideoFrame::Format_YUYV:
    case QVideoFrame::Format_UYVY: {
        const int first = frame.pixelFormat() == QVideoFrame::Format_YUYV ? 0 : 1;
        image = QImage(w, h, QImage::Format_Grayscale8);
        for (int y = 0; y < h; ++y) {
            const uchar *line = bits + y * stride;
            uchar *out = image.scanLine(y);
            for (int x = 0; x < w; ++x)
                out[x] = line[2 * x + first];
        }
        break;
    }
    default: {
        const QImage::Format format = QVideoFrame::imageFormatFromPixelFormat(frame.pixelFormat());
        if (format != QImage::Format_Invalid)
            image = QImage(bits, w, h, stride, format).convertToFormat(QImage::Format_Grayscale8);
        break;
    }
    }
    frame.unmap();
    return image;
}

}

QrScanner::QrScanner(QObject *parent)
    : QObject(parent)
{
    connect(&m_watcher, &QFutureWatcher<QString>::finished, this, &QrScanner::done);
}

QrScanner::~QrScanner()
{
    m_watcher.waitForFinished();
}

void QrScanner::setCamera(QObject *camera)
{
    if (m_camera == camera)
        return;
    m_camera = camera;
    emit cameraChanged();
    connectProbe();
}

void QrScanner::setRunning(bool running)
{
    if (m_running == running)
        return;
    m_running = running;
    emit runningChanged();
    if (running && !m_probe)
        connectProbe();
}

// The QML Camera's QCamera, through its mediaObject property
void QrScanner::connectProbe()
{
    if (m_probe) {
        delete m_probe;
        m_probe = nullptr;
    }
    if (m_probing) {
        m_probing = false;
        emit probingChanged();
    }
    if (!m_camera)
        return;
    QMediaObject *media = qobject_cast<QMediaObject *>(m_camera->property("mediaObject").value<QObject *>());
    if (!media)
        return;
    m_probe = new QVideoProbe(this);
    if (!m_probe->setSource(media)) {
        qCInfo(lcScanner) << "the camera gives no frames to read; using grabs of the viewfinder";
        delete m_probe;
        m_probe = nullptr;
        return;
    }
    connect(m_probe, &QVideoProbe::videoFrameProbed, this, &QrScanner::frame);
}

void QrScanner::frame(const QVideoFrame &frame)
{
    if (!m_running || busy() || (m_last.isValid() && m_last.elapsed() < FrameInterval))
        return;
    const QImage image = greyOf(frame);
    if (image.isNull()) {
        // Frames only on the graphics card: the page grabs instead
        if (m_probing) {
            m_probing = false;
            emit probingChanged();
        }
        return;
    }
    if (!m_probing) {
        qCInfo(lcScanner) << "reading camera frames" << frame.pixelFormat() << frame.width() << frame.height();
        m_probing = true;
        emit probingChanged();
    }
    start(image, false);
}

void QrScanner::scanGrab(QObject *grabResult)
{
    if (!grabResult || !m_running || busy())
        return;
    const QImage image = grabResult->property("image").value<QImage>();
    if (!image.isNull())
        start(image, false);
}

void QrScanner::scanFile(const QString &path)
{
    QString local = path;
    if (local.startsWith(QLatin1String("file://")))
        local = QUrl(local).toLocalFile();
    QImageReader reader(local);
    reader.setAutoTransform(true);
    const QImage image = reader.read();
    if (image.isNull()) {
        emit fileDone(QString());
        return;
    }
    m_watcher.waitForFinished();
    start(image, true);
}

void QrScanner::start(const QImage &image, bool fromFile)
{
    m_fromFile = fromFile;
    m_last.start();
    m_watcher.setFuture(QtConcurrent::run([image]() { return QrDecoder::decode(image); }));
    emit busyChanged();
}

void QrScanner::done()
{
    emit busyChanged();
    const QString text = m_watcher.result();
    if (m_fromFile)
        emit fileDone(text);
    else if (!text.isEmpty() && m_running)
        emit found(text);
}
