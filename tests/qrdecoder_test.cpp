// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for src/qrdecoder.cpp. Run with tools/run-tests.sh.
//
// tests/qr/ has QR codes made with the segno Python library (one pixel a
// module, a quiet zone of four), each NAME.png with its text in NAME.txt.
// Every code is read as it is, enlarged, and in harder pictures: turned,
// tilted in perspective, mirrored, inverted, blurred, with noise and
// uneven light, and with damaged modules for the error correction.

#include <cmath>
#include <cstdio>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QTransform>
#include "qrdecoder.h"

static int fails = 0;
static int passes = 0;
static void check(bool ok, const QString &what)
{
    if (!ok) {
        printf("FAIL %s\n", qPrintable(what));
        ++fails;
    } else {
        ++passes;
    }
}

// A deterministic random number, so that failures repeat
static unsigned seed = 12345;
static int randomBelow(int n)
{
    seed = seed * 1103515245u + 12345u;
    return int((seed >> 8) % unsigned(n));
}

static QImage enlarged(const QImage &code, int scale)
{
    return code.convertToFormat(QImage::Format_RGB32).scaled(code.size() * scale, Qt::IgnoreAspectRatio, Qt::FastTransformation);
}

// The code drawn into a grey photo-like picture through a transform
// (each pixel looked up through the inverse, mixed from its four
// neighbours; QPainter leaves dark streaks at the edges in perspective)
static QImage scene(const QImage &code, const QTransform &transform, int side, bool smooth)
{
    QImage picture(side, side, QImage::Format_RGB32);
    const QTransform back = transform.inverted();
    const QImage source = code.convertToFormat(QImage::Format_RGB32);
    const int w = source.width(), h = source.height();
    auto grey = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= h)
            return 125.0;
        return double(qGray(source.pixel(x, y)));
    };
    for (int y = 0; y < side; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(picture.scanLine(y));
        for (int x = 0; x < side; ++x) {
            const QPointF at = back.map(QPointF(x + 0.5, y + 0.5));
            double g;
            if (smooth) {
                const double fx = at.x() - 0.5, fy = at.y() - 0.5;
                const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
                const double ax = fx - x0, ay = fy - y0;
                g = (grey(x0, y0) * (1 - ax) + grey(x0 + 1, y0) * ax) * (1 - ay)
                        + (grey(x0, y0 + 1) * (1 - ax) + grey(x0 + 1, y0 + 1) * ax) * ay;
            } else {
                g = grey(int(std::floor(at.x())), int(std::floor(at.y())));
            }
            const int v = int(g + 0.5);
            line[x] = qRgb(v, v, v);
        }
    }
    return picture;
}

static void addNoise(QImage *picture, int amount)
{
    for (int y = 0; y < picture->height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(picture->scanLine(y));
        for (int x = 0; x < picture->width(); ++x) {
            const int g = qBound(0, qGray(line[x]) + randomBelow(2 * amount + 1) - amount, 255);
            line[x] = qRgb(g, g, g);
        }
    }
}

// Light that falls off from one corner, as on a photographed screen
static void unevenLight(QImage *picture)
{
    const int w = picture->width(), h = picture->height();
    for (int y = 0; y < h; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(picture->scanLine(y));
        for (int x = 0; x < w; ++x) {
            const double light = 1.0 - 0.55 * (double(x) / w + double(y) / h) / 2;
            const int g = qMin(255, int(qGray(line[x]) * light) + 20);
            line[x] = qRgb(g, g, g);
        }
    }
}

static QImage blurred(const QImage &picture)
{
    const QSize size = picture.size();
    return picture.scaled(size / 2, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
            .scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

// A photographed screen glows: light spreads into the dark modules, so
// they come out thin (each pass takes one pixel off every dark edge)
static QImage glowing(const QImage &picture, int passes)
{
    QImage out = picture.convertToFormat(QImage::Format_RGB32);
    for (int pass = 0; pass < passes; ++pass) {
        const QImage in = out;
        for (int y = 1; y + 1 < in.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(out.scanLine(y));
            for (int x = 1; x + 1 < in.width(); ++x) {
                int g = 0;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx)
                        g = qMax(g, qGray(in.pixel(x + dx, y + dy)));
                }
                line[x] = qRgb(g, g, g);
            }
        }
    }
    return out;
}

static QImage inverted(const QImage &picture)
{
    QImage copy = picture.convertToFormat(QImage::Format_RGB32);
    copy.invertPixels();
    return copy;
}

// The modules of a one-pixel-a-module code with a quiet zone of four
static QVector<bool> modulesOf(const QImage &code, int *size)
{
    *size = code.width() - 8;
    QVector<bool> modules(*size * *size);
    for (int y = 0; y < *size; ++y) {
        for (int x = 0; x < *size; ++x)
            modules[y * *size + x] = qGray(code.pixel(x + 4, y + 4)) < 128;
    }
    return modules;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QString folder = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("qr");
    const bool all = argc > 2;   // every variant for every code (slow)
    QDir dir(folder);
    const QStringList names = dir.entryList(QStringList() << QStringLiteral("*.png"), QDir::Files, QDir::Name);
    check(!names.isEmpty(), QStringLiteral("codes in ") + folder);

    int index = 0;
    for (const QString &name : names) {
        const QString base = name.left(name.size() - 4);
        QFile file(dir.filePath(base + QStringLiteral(".txt")));
        if (!file.open(QIODevice::ReadOnly)) {
            check(false, base + QStringLiteral(": no text"));
            continue;
        }
        const QString expected = QString::fromUtf8(file.readAll());
        const QImage code = QImage(dir.filePath(name)).convertToFormat(QImage::Format_RGB32);
        const int side = code.width();
        auto expect = [&](const QImage &picture, const char *how) {
            const QString got = QrDecoder::decode(picture);
            check(got == expected, base + QLatin1Char(' ') + QLatin1String(how)
                  + (got.isEmpty() ? QStringLiteral(": nothing read") : QStringLiteral(": got ") + got.left(60)));
        };

        // The modules themselves, also with damage up to what the level mends
        int size = 0;
        const QVector<bool> modules = modulesOf(code, &size);
        check(QrDecoder::decodeModules(modules, size) == expected, base + QStringLiteral(" modules"));
        {
            // A few flipped modules in the middle of the data (not the
            // finders or the format): every level mends at least these
            QVector<bool> damaged = modules;
            for (int i = 0; i < 3; ++i) {
                const int x = 9 + randomBelow(size - 17), y = 9 + randomBelow(size - 17);
                damaged[y * size + x] = !damaged[y * size + x];
            }
            check(QrDecoder::decodeModules(damaged, size) == expected, base + QStringLiteral(" damaged modules"));
        }

        expect(code, "as it is");
        expect(enlarged(code, 4), "enlarged");
        const bool hard = all || index % 5 == 0 || base == QLatin1String("login");
        ++index;
        if (!hard)
            continue;

        const int scale = qMax(3, 600 / side);
        const QImage big = enlarged(code, scale);
        const int bigSide = big.width();
        const int canvas = bigSide + bigSide / 2;

        QTransform turn;
        turn.translate(canvas / 2.0, canvas / 2.0);
        turn.rotate(23);
        turn.translate(-bigSide / 2.0, -bigSide / 2.0);
        turn.scale(0.85, 0.85);
        expect(scene(big, turn, canvas, true), "turned 23 degrees");

        QTransform upside;
        upside.translate(canvas / 2.0, canvas / 2.0);
        upside.rotate(180 + 7);
        upside.translate(-bigSide / 2.0, -bigSide / 2.0);
        upside.scale(0.85, 0.85);
        expect(scene(big, upside, canvas, true), "upside down");

        QTransform tilt;
        const QPolygonF square(QVector<QPointF>() << QPointF(0, 0) << QPointF(bigSide, 0)
                               << QPointF(bigSide, bigSide) << QPointF(0, bigSide));
        const double c = canvas;
        const QPolygonF tilted(QVector<QPointF>() << QPointF(c * 0.12, c * 0.08) << QPointF(c * 0.90, c * 0.16)
                               << QPointF(c * 0.82, c * 0.92) << QPointF(c * 0.06, c * 0.80));
        if (QTransform::quadToQuad(square, tilted, tilt)) {
            const QImage photo = scene(big, tilt, canvas, true);
            expect(photo, "tilted");
            QImage noisy = photo;
            unevenLight(&noisy);
            addNoise(&noisy, 25);
            expect(noisy, "tilted, uneven light and noise");
            expect(blurred(photo), "tilted and blurred");
        }

        // A photo of a bright laptop screen: dark modules come out thin,
        // a quarter of a module off each dark edge (as measured in a real
        // photo), a little blurred and turned
        for (const int moduleSize : {6, 8}) {
            const QImage dots = enlarged(code, moduleSize);
            QTransform slight;
            const int dotsSide = dots.width();
            slight.translate(dotsSide * 0.6, dotsSide * 0.6);
            slight.rotate(90 + 4);
            slight.translate(-dotsSide / 2.0, -dotsSide / 2.0);
            expect(blurred(glowing(scene(dots, slight, int(dotsSide * 1.2), true), moduleSize / 4)),
                   moduleSize == 6 ? "glowing screen, modules of 6" : "glowing screen, modules of 8");
        }

        expect(big.mirrored(true, false), "mirrored");
        expect(inverted(big), "inverted");
    }

    printf("%d checks passed\n", passes);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
