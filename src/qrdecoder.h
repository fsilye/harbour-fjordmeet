// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_QRDECODER_H
#define FJORDMEET_QRDECODER_H

#include <QImage>
#include <QString>
#include <QVector>

// A QR code reader of FjordMeet's own (0.14), written from the QR code
// standard (ISO/IEC 18004) for logging in with the QR code Nextcloud shows
// for an app password. It reads Model 2 codes of all versions (1-40), all
// error correction levels, numeric, alphanumeric and byte data; turned,
// tilted and mirrored codes too.
namespace QrDecoder {

// The text of a QR code in the picture, or an empty string if none is found
QString decode(const QImage &image);

// For tests: the text of a code given as its modules row by row
// (true = dark), size x size; empty if it cannot be read
QString decodeModules(const QVector<bool> &modules, int size);

}

#endif
