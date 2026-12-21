// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "qrscanner.h"
#include "qrdecoder.h"

#include <algorithm>

#include <QDateTime>
#include <QDir>
#include <QImageReader>
#include <QLoggingCategory>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QUrl>
#include <QtConcurrent>

Q_LOGGING_CATEGORY(lcScanner, "fjordmeet.qr")

QrScanner::QrScanner(QObject *parent)
    : QObject(parent)
{
    connect(&m_watcher, &QFutureWatcher<QString>::finished, this, &QrScanner::done);
}

QrScanner::~QrScanner()
{
    m_watcher.waitForFinished();
}

void QrScanner::scanItem(QQuickItem *item)
{
    if (!item || busy())
        return;
    QQuickWindow *window = item->window();
    if (!window || !item->isVisible())
        return;
    const QImage shot = window->grabWindow();
    if (shot.isNull())
        return;
    // The item's place in the window, in the grab's pixels
    // (a little inside, so the frame's corner marks are left out)
    const double inset = std::min(item->width(), item->height()) * 0.04;
    const QRectF area = item->mapRectToScene(QRectF(inset, inset, item->width() - 2 * inset, item->height() - 2 * inset));
    const double sx = double(shot.width()) / window->width();
    const double sy = double(shot.height()) / window->height();
    const QRect crop = QRect(qRound(area.x() * sx), qRound(area.y() * sy),
                             qRound(area.width() * sx), qRound(area.height() * sy))
            .intersected(shot.rect());
    if (crop.width() < 21 || crop.height() < 21)
        return;
    if (m_count == 0)
        qCInfo(lcScanner) << "window" << window->size() << "grab" << shot.size() << shot.format() << "reading" << crop;
    start(shot.copy(crop), false);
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
        qCInfo(lcScanner) << "cannot read" << local << reader.errorString();
        emit fileDone(QString());
        return;
    }
    m_watcher.waitForFinished();
    start(image, true);
}

QString QrScanner::saveLastPicture() const
{
    if (m_last.isNull())
        return QString();
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    QDir().mkpath(folder);
    const QString path = folder + QStringLiteral("/fjordmeet-qr-")
            + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")) + QStringLiteral(".png");
    return m_last.save(path) ? path : QString();
}

void QrScanner::start(const QImage &image, bool fromFile)
{
    m_fromFile = fromFile;
    m_last = image;
    m_watcher.setFuture(QtConcurrent::run([image]() { return QrDecoder::decode(image); }));
    emit busyChanged();
}

void QrScanner::done()
{
    emit busyChanged();
    const QString text = m_watcher.result();
    ++m_count;
    emit countChanged();
    if (m_fromFile)
        emit fileDone(text);
    else if (!text.isEmpty())
        emit found(text);
}
