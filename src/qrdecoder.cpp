// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "qrdecoder.h"

#include <QByteArray>
#include <QTextCodec>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// How it works, in the order the picture is read:
//  1. The picture becomes black and white, with a threshold that follows
//     the local brightness (a screen photographed with glare, shadows).
//  2. The three finder patterns (the big squares in the corners) are found
//     by their 1:1:3:1:1 rhythm of dark and light, across and down.
//  3. From their distance the size of the code follows; the alignment
//     pattern near the fourth corner gives the tilt.
//  4. Every module is read through that perspective; then the format
//     (error correction level and mask), the data codewords in their
//     zigzag order, Reed-Solomon correction, and the data segments.
// The tables and rules are those of the standard; the code is our own.

namespace {

// ---------------------------------------------------------------------------
// Reed-Solomon over GF(256) with x^8 + x^4 + x^3 + x^2 + 1, as QR codes use

struct Field {
    uint8_t exp[512];
    uint8_t log[256];
    Field()
    {
        int x = 1;
        for (int i = 0; i < 255; ++i) {
            exp[i] = uint8_t(x);
            log[x] = uint8_t(i);
            x <<= 1;
            if (x & 0x100)
                x ^= 0x11D;
        }
        for (int i = 255; i < 512; ++i)
            exp[i] = exp[i - 255];
        log[0] = 0;
    }
    uint8_t mul(uint8_t a, uint8_t b) const { return a && b ? exp[log[a] + log[b]] : 0; }
    uint8_t div(uint8_t a, uint8_t b) const { return a ? exp[log[a] + 255 - log[b]] : 0; }
    uint8_t power(int i) const
    {
        i %= 255;
        if (i < 0)
            i += 255;
        return exp[i];
    }
};

const Field &field()
{
    static const Field f;
    return f;
}

// p has the lowest power first
uint8_t evaluate(const std::vector<uint8_t> &p, uint8_t x)
{
    const Field &f = field();
    uint8_t r = 0;
    for (int i = int(p.size()) - 1; i >= 0; --i)
        r = f.mul(r, x) ^ p[i];
    return r;
}

// Corrects one block (data and then error correction codewords, highest
// power first) in place; false if it has more errors than can be mended.
bool correctBlock(std::vector<uint8_t> &block, int ecCount)
{
    const Field &f = field();
    const int n = int(block.size());
    std::vector<uint8_t> syndromes(ecCount);
    bool clean = true;
    for (int j = 0; j < ecCount; ++j) {
        const uint8_t x = f.power(j);
        uint8_t r = 0;
        for (int k = 0; k < n; ++k)
            r = f.mul(r, x) ^ block[k];
        syndromes[j] = r;
        if (r)
            clean = false;
    }
    if (clean)
        return true;

    // Berlekamp-Massey: the error locator
    std::vector<uint8_t> locator{1}, previous{1};
    int errors = 0, shift = 1;
    uint8_t previousDiscrepancy = 1;
    for (int i = 0; i < ecCount; ++i) {
        uint8_t d = syndromes[i];
        for (int k = 1; k <= errors && k < int(locator.size()); ++k)
            d ^= f.mul(locator[k], syndromes[i - k]);
        if (!d) {
            ++shift;
            continue;
        }
        const std::vector<uint8_t> before = locator;
        const uint8_t factor = f.div(d, previousDiscrepancy);
        if (locator.size() < previous.size() + shift)
            locator.resize(previous.size() + shift, 0);
        for (size_t k = 0; k < previous.size(); ++k)
            locator[k + shift] ^= f.mul(factor, previous[k]);
        if (2 * errors <= i) {
            errors = i + 1 - errors;
            previous = before;
            previousDiscrepancy = d;
            shift = 1;
        } else {
            ++shift;
        }
    }
    if (2 * errors > ecCount)
        return false;
    locator.resize(errors + 1, 0);

    // Chien search: where the errors are (power i = i places from the end)
    std::vector<int> places;
    for (int i = 0; i < n; ++i) {
        if (evaluate(locator, f.power(-i)) == 0)
            places.push_back(i);
    }
    if (int(places.size()) != errors)
        return false;

    // Forney: how big they are
    std::vector<uint8_t> evaluator(ecCount, 0);
    for (int i = 0; i < ecCount; ++i) {
        for (int k = 0; k <= errors && k <= i; ++k)
            evaluator[i] ^= f.mul(syndromes[i - k], locator[k]);
    }
    std::vector<uint8_t> derivative(std::max(errors, 1), 0);
    for (int k = 1; k <= errors; k += 2)
        derivative[k - 1] = locator[k];
    for (int i : places) {
        const uint8_t inverse = f.power(-i);
        const uint8_t denominator = evaluate(derivative, inverse);
        if (!denominator)
            return false;
        block[n - 1 - i] ^= f.mul(f.power(i), f.div(evaluate(evaluator, inverse), denominator));
    }
    return true;
}

// ---------------------------------------------------------------------------
// The symbol: tables from the standard

// Levels in the order L, M, Q, H; versions 1-40 (index 0 unused)
const int EcPerBlock[4][41] = {
    {0, 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28,
     28, 28, 30, 30, 26, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},
    {0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26,
     26, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28},
    {0, 13, 22, 18, 26, 18, 24, 18, 22, 20, 24, 28, 26, 24, 20, 30, 24, 28, 28, 26, 30,
     28, 30, 30, 30, 30, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},
    {0, 17, 28, 22, 16, 22, 28, 26, 26, 24, 28, 24, 28, 22, 24, 24, 30, 28, 28, 26, 28,
     30, 24, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},
};
const int BlockCount[4][41] = {
    {0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8,
     8, 9, 9, 10, 12, 12, 12, 13, 14, 15, 16, 17, 18, 19, 19, 20, 21, 22, 24, 25},
    {0, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16,
     17, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31, 33, 35, 37, 38, 40, 43, 45, 47, 49},
    {0, 1, 1, 2, 2, 4, 4, 6, 6, 8, 8, 8, 10, 12, 16, 12, 17, 16, 18, 21, 20,
     23, 23, 25, 27, 29, 34, 34, 35, 38, 40, 43, 45, 48, 51, 53, 56, 59, 62, 65, 68},
    {0, 1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18, 16, 19, 21, 25, 25,
     25, 34, 30, 32, 35, 37, 40, 42, 45, 48, 51, 54, 57, 60, 63, 66, 70, 74, 77, 81},
};

// Centres of the alignment patterns along one side
std::vector<int> alignmentCentres(int version)
{
    if (version < 2)
        return {};
    const int count = version / 7 + 2;
    const int size = version * 4 + 17;
    const int step = version == 32 ? 26 : (version * 4 + count * 2 + 1) / (count * 2 - 2) * 2;
    std::vector<int> centres(count);
    centres[0] = 6;
    for (int i = count - 1, p = size - 7; i >= 1; --i, p -= step)
        centres[i] = p;
    return centres;
}

// Modules that are not data: finders, separators, format and version
// information, timing and alignment patterns
std::vector<uint8_t> functionModules(int version)
{
    const int size = version * 4 + 17;
    std::vector<uint8_t> mask(size * size, 0);
    auto mark = [&](int x0, int y0, int w, int h) {
        for (int y = std::max(0, y0); y < std::min(size, y0 + h); ++y) {
            for (int x = std::max(0, x0); x < std::min(size, x0 + w); ++x)
                mask[y * size + x] = 1;
        }
    };
    mark(0, 0, 9, 9);
    mark(size - 8, 0, 8, 9);
    mark(0, size - 8, 9, 8);
    mark(6, 0, 1, size);
    mark(0, 6, size, 1);
    const std::vector<int> centres = alignmentCentres(version);
    const int last = int(centres.size()) - 1;
    for (int i = 0; i <= last; ++i) {
        for (int j = 0; j <= last; ++j) {
            if ((i == 0 && j == 0) || (i == 0 && j == last) || (i == last && j == 0))
                continue;
            mark(centres[i] - 2, centres[j] - 2, 5, 5);
        }
    }
    if (version >= 7) {
        mark(size - 11, 0, 3, 6);
        mark(0, size - 11, 6, 3);
    }
    return mask;
}

bool masked(int mask, int x, int y)
{
    switch (mask) {
    case 0: return (y + x) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (y + x) % 3 == 0;
    case 4: return (y / 2 + x / 3) % 2 == 0;
    case 5: return (y * x) % 2 + (y * x) % 3 == 0;
    case 6: return ((y * x) % 2 + (y * x) % 3) % 2 == 0;
    default: return ((y + x) % 2 + (y * x) % 3) % 2 == 0;
    }
}

int bitCount(unsigned v)
{
    int n = 0;
    for (; v; v &= v - 1)
        ++n;
    return n;
}

struct Grid {
    int size = 0;
    std::vector<uint8_t> modules;
    int at(int x, int y) const { return modules[y * size + x]; }
};

// The format information: (level bits << 3) | mask, or -1
int readFormat(const Grid &g)
{
    const int s = g.size;
    int first = 0;
    for (int x = 0; x < 6; ++x)
        first = (first << 1) | g.at(x, 8);
    first = (first << 1) | g.at(7, 8);
    first = (first << 1) | g.at(8, 8);
    first = (first << 1) | g.at(8, 7);
    for (int y = 5; y >= 0; --y)
        first = (first << 1) | g.at(8, y);
    int second = 0;
    for (int y = s - 1; y >= s - 7; --y)
        second = (second << 1) | g.at(8, y);
    for (int x = s - 8; x < s; ++x)
        second = (second << 1) | g.at(x, 8);

    int best = -1, bestDistance = 4;
    for (int data = 0; data < 32; ++data) {
        int rest = data << 10;
        for (int i = 14; i >= 10; --i) {
            if (rest & (1 << i))
                rest ^= 0x537 << (i - 10);
        }
        const int code = ((data << 10) | rest) ^ 0x5412;
        const int distance = std::min(bitCount(unsigned(code ^ first)), bitCount(unsigned(code ^ second)));
        if (distance < bestDistance) {
            bestDistance = distance;
            best = data;
        }
    }
    return best;
}

// The version from the version information (7 and up), or 0
int readVersion(const Grid &g)
{
    const int s = g.size;
    int first = 0, second = 0;
    for (int y = 5; y >= 0; --y) {
        for (int x = s - 9; x >= s - 11; --x)
            first = (first << 1) | g.at(x, y);
    }
    for (int x = 5; x >= 0; --x) {
        for (int y = s - 9; y >= s - 11; --y)
            second = (second << 1) | g.at(x, y);
    }
    int best = 0, bestDistance = 4;
    for (int version = 7; version <= 40; ++version) {
        int rest = version << 12;
        for (int i = 17; i >= 12; --i) {
            if (rest & (1 << i))
                rest ^= 0x1F25 << (i - 12);
        }
        const int code = (version << 12) | rest;
        const int distance = std::min(bitCount(unsigned(code ^ first)), bitCount(unsigned(code ^ second)));
        if (distance < bestDistance) {
            bestDistance = distance;
            best = version;
        }
    }
    return best;
}

class BitReader {
public:
    explicit BitReader(const std::vector<uint8_t> &bytes) : m_bytes(bytes) {}
    int left() const { return int(m_bytes.size()) * 8 - m_position; }
    int read(int count)
    {
        int v = 0;
        for (int i = 0; i < count; ++i, ++m_position)
            v = (v << 1) | ((m_bytes[m_position / 8] >> (7 - m_position % 8)) & 1);
        return v;
    }
private:
    const std::vector<uint8_t> &m_bytes;
    int m_position = 0;
};

// The data segments; false if they do not add up
bool readSegments(const std::vector<uint8_t> &data, int version, QByteArray *text, int *eci)
{
    static const char Alphanumeric[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";
    // Bits of the character count, by version range 1-9, 10-26, 27-40
    static const int NumericCount[3] = {10, 12, 14};
    static const int AlphanumericCount[3] = {9, 11, 13};
    static const int KanjiCount[3] = {8, 10, 12};
    const int range = version < 10 ? 0 : version < 27 ? 1 : 2;
    BitReader bits(data);
    while (bits.left() >= 4) {
        const int mode = bits.read(4);
        if (mode == 0)
            break;
        if (mode == 1) {   // numeric
            const int width = NumericCount[range];
            if (bits.left() < width)
                return false;
            int count = bits.read(width);
            while (count >= 3) {
                if (bits.left() < 10)
                    return false;
                const int v = bits.read(10);
                if (v > 999)
                    return false;
                text->append(QByteArray::number(v).rightJustified(3, '0'));
                count -= 3;
            }
            if (count > 0) {
                const int width2 = count == 2 ? 7 : 4;
                if (bits.left() < width2)
                    return false;
                const int v = bits.read(width2);
                text->append(QByteArray::number(v).rightJustified(count, '0'));
            }
        } else if (mode == 2) {   // alphanumeric
            const int width = AlphanumericCount[range];
            if (bits.left() < width)
                return false;
            int count = bits.read(width);
            while (count >= 2) {
                if (bits.left() < 11)
                    return false;
                const int v = bits.read(11);
                if (v >= 45 * 45)
                    return false;
                text->append(Alphanumeric[v / 45]);
                text->append(Alphanumeric[v % 45]);
                count -= 2;
            }
            if (count == 1) {
                if (bits.left() < 6)
                    return false;
                const int v = bits.read(6);
                if (v >= 45)
                    return false;
                text->append(Alphanumeric[v]);
            }
        } else if (mode == 4) {   // bytes
            const int width = range == 0 ? 8 : 16;
            if (bits.left() < width)
                return false;
            const int count = bits.read(width);
            if (bits.left() < count * 8)
                return false;
            for (int i = 0; i < count; ++i)
                text->append(char(bits.read(8)));
        } else if (mode == 7) {   // ECI: which character set the bytes are in
            if (bits.left() < 8)
                return false;
            int v = bits.read(8);
            if ((v & 0x80) == 0) {
                *eci = v;
            } else if ((v & 0xC0) == 0x80) {
                if (bits.left() < 8)
                    return false;
                *eci = ((v & 0x3F) << 8) | bits.read(8);
            } else if ((v & 0xE0) == 0xC0) {
                if (bits.left() < 16)
                    return false;
                *eci = ((v & 0x1F) << 16) | bits.read(16);
            } else {
                return false;
            }
        } else if (mode == 8) {   // kanji: not used in login codes, skipped
            const int width = KanjiCount[range];
            if (bits.left() < width)
                return false;
            const int count = bits.read(width);
            if (bits.left() < count * 13)
                return false;
            for (int i = 0; i < count; ++i)
                bits.read(13);
            text->append('?');
        } else if (mode == 3) {   // structured append: one part of several
            if (bits.left() < 16)
                return false;
            bits.read(16);
        } else if (mode == 5) {   // FNC1 in first position
        } else if (mode == 9) {   // FNC1 in second position
            if (bits.left() < 8)
                return false;
            bits.read(8);
        } else {
            return false;
        }
    }
    return true;
}

QString toText(const QByteArray &bytes, int eci)
{
    QTextCodec *utf8 = QTextCodec::codecForName("UTF-8");
    if (eci == 26 || eci < 0) {
        QTextCodec::ConverterState state;
        const QString text = utf8->toUnicode(bytes.constData(), bytes.size(), &state);
        if (state.invalidChars == 0 && state.remainingChars == 0)
            return text;
    }
    return QString::fromLatin1(bytes);
}

QString decodeGrid(const Grid &g)
{
    const int size = g.size;
    if (size < 21 || size > 177 || (size - 17) % 4 != 0)
        return QString();
    const int version = (size - 17) / 4;
    const int format = readFormat(g);
    if (format < 0)
        return QString();
    // Format bits 01 = L, 00 = M, 11 = Q, 10 = H
    static const int LevelOfBits[4] = {1, 0, 3, 2};
    const int level = LevelOfBits[format >> 3];
    const int mask = format & 7;

    const std::vector<uint8_t> function = functionModules(version);
    std::vector<uint8_t> codewords;
    int current = 0, count = 0;
    bool upward = true;
    for (int right = size - 1; right >= 1; right -= 2) {
        if (right == 6)
            right = 5;
        for (int k = 0; k < size; ++k) {
            const int y = upward ? size - 1 - k : k;
            for (int dx = 0; dx < 2; ++dx) {
                const int x = right - dx;
                if (function[y * size + x])
                    continue;
                current = (current << 1) | (g.at(x, y) ^ (masked(mask, x, y) ? 1 : 0));
                if (++count == 8) {
                    codewords.push_back(uint8_t(current));
                    current = 0;
                    count = 0;
                }
            }
        }
        upward = !upward;
    }

    const int ec = EcPerBlock[level][version];
    const int blocks = BlockCount[level][version];
    const int total = int(codewords.size());
    const int dataTotal = total - ec * blocks;
    if (dataTotal <= 0)
        return QString();
    const int shortLength = dataTotal / blocks;
    const int longBlocks = dataTotal % blocks;
    std::vector<std::vector<uint8_t>> parts(blocks);
    int index = 0;
    for (int i = 0; i <= shortLength; ++i) {
        for (int b = 0; b < blocks; ++b) {
            const int length = shortLength + (b >= blocks - longBlocks ? 1 : 0);
            if (i < length)
                parts[b].push_back(codewords[index++]);
        }
    }
    for (int i = 0; i < ec; ++i) {
        for (int b = 0; b < blocks; ++b)
            parts[b].push_back(codewords[index++]);
    }
    std::vector<uint8_t> data;
    for (std::vector<uint8_t> &part : parts) {
        if (!correctBlock(part, ec))
            return QString();
        data.insert(data.end(), part.begin(), part.end() - ec);
    }

    QByteArray bytes;
    int eci = -1;
    if (!readSegments(data, version, &bytes, &eci) || bytes.isEmpty())
        return QString();
    return toText(bytes, eci);
}

// ---------------------------------------------------------------------------
// The picture

struct Picture {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> dark;
    bool at(int x, int y) const
    {
        return x >= 0 && y >= 0 && x < width && y < height && dark[y * width + x];
    }
};

// Grey values of the picture, at most limit pixels on the long side
QImage greyOf(const QImage &image, int limit)
{
    QImage scaled = image;
    const int longSide = std::max(image.width(), image.height());
    if (longSide > limit)
        scaled = image.scaled(image.size() * (double(limit) / longSide), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    return scaled.convertToFormat(QImage::Format_Grayscale8);
}

// Dark where darker than the neighbourhood (threshold following the light);
// the neighbourhood reaches the long side / reach each way
Picture localThreshold(const QImage &grey, int reach = 12)
{
    Picture p;
    p.width = grey.width();
    p.height = grey.height();
    p.dark.assign(p.width * p.height, 0);
    const int w = p.width, h = p.height;
    std::vector<int64_t> sum((w + 1) * (h + 1), 0);
    for (int y = 0; y < h; ++y) {
        const uchar *line = grey.constScanLine(y);
        int64_t row = 0;
        for (int x = 0; x < w; ++x) {
            row += line[x];
            sum[(y + 1) * (w + 1) + x + 1] = sum[y * (w + 1) + x + 1] + row;
        }
    }
    const int r = std::max(4, std::max(w, h) / reach);
    for (int y = 0; y < h; ++y) {
        const uchar *line = grey.constScanLine(y);
        const int y0 = std::max(0, y - r), y1 = std::min(h, y + r + 1);
        for (int x = 0; x < w; ++x) {
            const int x0 = std::max(0, x - r), x1 = std::min(w, x + r + 1);
            const int64_t area = int64_t(x1 - x0) * (y1 - y0);
            const int64_t total = sum[y1 * (w + 1) + x1] - sum[y0 * (w + 1) + x1]
                    - sum[y1 * (w + 1) + x0] + sum[y0 * (w + 1) + x0];
            p.dark[y * w + x] = int64_t(line[x]) * area * 100 <= total * 85 ? 1 : 0;
        }
    }
    return p;
}

// Dark where darker than one threshold for the whole picture (Otsu's)
Picture globalThreshold(const QImage &grey)
{
    Picture p;
    p.width = grey.width();
    p.height = grey.height();
    p.dark.assign(p.width * p.height, 0);
    std::vector<int64_t> histogram(256, 0);
    for (int y = 0; y < p.height; ++y) {
        const uchar *line = grey.constScanLine(y);
        for (int x = 0; x < p.width; ++x)
            ++histogram[line[x]];
    }
    const int64_t count = int64_t(p.width) * p.height;
    double all = 0;
    for (int i = 0; i < 256; ++i)
        all += double(i) * histogram[i];
    double below = 0, bestSpread = -1;
    int64_t weight = 0;
    int threshold = 128;
    for (int t = 0; t < 256; ++t) {
        weight += histogram[t];
        if (weight == 0)
            continue;
        if (weight == count)
            break;
        below += double(t) * histogram[t];
        const double m1 = below / weight;
        const double m2 = (all - below) / (count - weight);
        const double spread = double(weight) * (count - weight) * (m1 - m2) * (m1 - m2);
        if (spread > bestSpread) {
            bestSpread = spread;
            threshold = t;
        }
    }
    for (int y = 0; y < p.height; ++y) {
        const uchar *line = grey.constScanLine(y);
        for (int x = 0; x < p.width; ++x)
            p.dark[y * p.width + x] = line[x] <= threshold ? 1 : 0;
    }
    return p;
}

struct Point {
    double x = 0;
    double y = 0;
};

double distance(const Point &a, const Point &b)
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

struct Finder {
    Point centre;
    double module = 0;
    int hits = 0;
};

// Whether five runs have the 1:1:3:1:1 rhythm of a finder pattern. A
// photographed screen glows: light spreads into dark, so dark runs come out
// thin and light ones wide. The distances from one edge to the next edge
// of the same kind (dark + light pairs, 2:4:4:2) do not change with that,
// so those are compared.
bool finderRhythm(const int runs[5])
{
    for (int i = 0; i < 5; ++i) {
        if (runs[i] == 0)
            return false;
    }
    const int pairs[4] = {runs[0] + runs[1], runs[1] + runs[2], runs[2] + runs[3], runs[3] + runs[4]};
    const double module = (pairs[0] + pairs[1] + pairs[2] + pairs[3]) / 12.0;
    if (module < 1)
        return false;
    const double slack = std::max(module * 0.7, 1.0);
    if (std::abs(pairs[0] - 2 * module) > slack || std::abs(pairs[3] - 2 * module) > slack
            || std::abs(pairs[1] - 4 * module) > 1.5 * slack || std::abs(pairs[2] - 4 * module) > 1.5 * slack)
        return false;
    // The middle square is the widest dark part, and no part is far off
    if (runs[2] < runs[0] || runs[2] < runs[4] || runs[2] < 1.5 * module || runs[2] > 4.5 * module)
        return false;
    for (int i = 0; i < 5; i += 4) {
        if (runs[i] > 2 * module || runs[i + (i ? -1 : 1)] > 2.5 * module)
            return false;
    }
    return true;
}

// The size of a module from five finder runs, as above
double finderModule(const int runs[5])
{
    return (runs[0] + 2.0 * runs[1] + 2.0 * runs[2] + 2.0 * runs[3] + runs[4]) / 12.0;
}

// Reads the finder rhythm through (x, y) in direction (dx, dy). On success
// gives how far the centre of the middle square is from (x, y), and the
// size of a module along that line.
bool crossFinder(const Picture &p, int x, int y, int dx, int dy, int limit, double *offset, double *module)
{
    if (!p.at(x, y))
        return false;
    int runs[5] = {0, 0, 0, 0, 0};
    int i = 0;
    while (p.at(x - i * dx, y - i * dy)) {
        ++runs[2];
        if (++i > limit)
            return false;
    }
    const int back = i;
    while (!p.at(x - i * dx, y - i * dy)) {
        if (++runs[1] > limit || x - i * dx < 0 || y - i * dy < 0)
            return false;
        ++i;
    }
    while (p.at(x - i * dx, y - i * dy)) {
        if (++runs[0] > limit)
            return false;
        ++i;
    }
    i = 1;
    int forward = 0;
    while (p.at(x + i * dx, y + i * dy)) {
        ++runs[2];
        ++forward;
        if (++i > limit)
            return false;
    }
    while (!p.at(x + i * dx, y + i * dy)) {
        if (++runs[3] > limit || x + i * dx >= p.width || y + i * dy >= p.height)
            return false;
        ++i;
    }
    while (p.at(x + i * dx, y + i * dy)) {
        if (++runs[4] > limit)
            return false;
        ++i;
    }
    if (!finderRhythm(runs))
        return false;
    *offset = (forward - (back - 1)) / 2.0;
    *module = finderModule(runs);
    return true;
}

std::vector<Finder> findFinders(const Picture &p)
{
    std::vector<Finder> found;
    const int step = p.height > 1200 ? 2 : 1;
    std::vector<int> starts, lengths;
    for (int y = 0; y < p.height; y += step) {
        starts.clear();
        lengths.clear();
        // Runs of the row; the first one is dark
        int x = 0;
        while (x < p.width && !p.at(x, y))
            ++x;
        while (x < p.width) {
            const bool colour = p.at(x, y);
            const int start = x;
            while (x < p.width && p.at(x, y) == colour)
                ++x;
            starts.push_back(start);
            lengths.push_back(x - start);
        }
        for (size_t k = 0; k + 4 < lengths.size(); k += 2) {
            const int runs[5] = {lengths[k], lengths[k + 1], lengths[k + 2], lengths[k + 3], lengths[k + 4]};
            if (!finderRhythm(runs))
                continue;
            const double across = finderModule(runs);
            const int limit = int(across * 14) + 2;
            double cx = starts[k + 2] + lengths[k + 2] / 2.0;
            double offset = 0;
            double down = 0;
            if (!crossFinder(p, int(cx), y, 0, 1, limit, &offset, &down))
                continue;
            if (down < across * 0.5 || down > across * 2.0)
                continue;
            // Pixel i covers i to i + 1, so its middle is i + 0.5
            const double cy = y + 0.5 + offset;
            double again = 0;
            if (!crossFinder(p, int(cx), int(cy), 1, 0, limit, &offset, &again))
                continue;
            cx = int(cx) + 0.5 + offset;
            // Along a diagonal too, so that text and lines are not taken
            double slant = 0;
            if (!crossFinder(p, int(cx), int(cy), 1, 1, limit, &offset, &slant))
                continue;
            const double module = (again + down) / 2;
            bool merged = false;
            for (Finder &f : found) {
                if (std::abs(f.centre.x - cx) <= f.module * 2 && std::abs(f.centre.y - cy) <= f.module * 2
                        && module > f.module * 0.6 && module < f.module * 1.6) {
                    const double n = f.hits;
                    f.centre.x = (f.centre.x * n + cx) / (n + 1);
                    f.centre.y = (f.centre.y * n + cy) / (n + 1);
                    f.module = (f.module * n + module) / (n + 1);
                    ++f.hits;
                    merged = true;
                    break;
                }
            }
            if (!merged) {
                Finder f;
                f.centre = {cx, cy};
                f.module = module;
                f.hits = 1;
                found.push_back(f);
            }
        }
    }
    return found;
}

// A projective map from module coordinates to the picture. It is fitted
// in scaled coordinates so that the equations stay well conditioned.
struct Perspective {
    double h[8] = {1, 0, 0, 0, 1, 0, 0, 0};
    double inScale = 1, outScale = 1, outX = 0, outY = 0;

    Point map(double u, double v) const
    {
        u /= inScale;
        v /= inScale;
        const double d = h[6] * u + h[7] * v + 1;
        return {outX + outScale * (h[0] * u + h[1] * v + h[2]) / d,
                outY + outScale * (h[3] * u + h[4] * v + h[5]) / d};
    }

    // From four or more corresponding points (least squares when more);
    // false if they are degenerate
    bool fit(const Point *from, const Point *to, int count)
    {
        if (count < 4)
            return false;
        double maxIn = 1, cx = 0, cy = 0;
        for (int i = 0; i < count; ++i) {
            maxIn = std::max(maxIn, std::max(std::abs(from[i].x), std::abs(from[i].y)));
            cx += to[i].x / count;
            cy += to[i].y / count;
        }
        double spread = 1;
        for (int i = 0; i < count; ++i)
            spread = std::max(spread, std::max(std::abs(to[i].x - cx), std::abs(to[i].y - cy)));
        // Normal equations of the 2 count equations in the 8 unknowns
        double a[8][9] = {};
        for (int i = 0; i < count; ++i) {
            const double u = from[i].x / maxIn, v = from[i].y / maxIn;
            const double x = (to[i].x - cx) / spread, y = (to[i].y - cy) / spread;
            const double rows[2][9] = {{u, v, 1, 0, 0, 0, -u * x, -v * x, x},
                                       {0, 0, 0, u, v, 1, -u * y, -v * y, y}};
            for (const auto &row : rows) {
                for (int r = 0; r < 8; ++r) {
                    for (int c = 0; c < 9; ++c)
                        a[r][c] += row[r] * row[c];
                }
            }
        }
        for (int c = 0; c < 8; ++c) {
            int pivot = c;
            for (int r = c + 1; r < 8; ++r) {
                if (std::abs(a[r][c]) > std::abs(a[pivot][c]))
                    pivot = r;
            }
            if (std::abs(a[pivot][c]) < 1e-12)
                return false;
            if (pivot != c) {
                for (int k = 0; k < 9; ++k)
                    std::swap(a[c][k], a[pivot][k]);
            }
            for (int r = 0; r < 8; ++r) {
                if (r == c)
                    continue;
                const double factor = a[r][c] / a[c][c];
                for (int k = c; k < 9; ++k)
                    a[r][k] -= factor * a[c][k];
            }
        }
        for (int i = 0; i < 8; ++i)
            h[i] = a[i][8] / a[i][i];
        inScale = maxIn;
        outScale = spread;
        outX = cx;
        outY = cy;
        return true;
    }
    bool fit(const Point from[4], const Point to[4]) { return fit(from, to, 4); }
};

// The alignment pattern nearest to where it is expected, if one is there
bool findAlignment(const Picture &p, const Point &expected, double module, double reach, Point *found)
{
    const int radius = int(std::ceil(module * reach));
    const int x0 = std::max(0, int(expected.x) - radius), x1 = std::min(p.width - 1, int(expected.x) + radius);
    const int y0 = std::max(0, int(expected.y) - radius), y1 = std::min(p.height - 1, int(expected.y) + radius);
    auto near = [module](int run) { return run > module * 0.4 && run < module * 1.7; };
    // A light-dark-light rhythm of single modules through (x, y), along (dx, dy)
    auto cross = [&](int x, int y, int dx, int dy, double *centre) {
        if (!p.at(x, y))
            return false;
        int back = 0, forward = 0, lightBack = 0, lightForward = 0;
        const int limit = int(module * 3) + 2;
        while (p.at(x - (back + 1) * dx, y - (back + 1) * dy) && back < limit)
            ++back;
        while (p.at(x + (forward + 1) * dx, y + (forward + 1) * dy) && forward < limit)
            ++forward;
        while (!p.at(x - (back + 1 + lightBack) * dx, y - (back + 1 + lightBack) * dy) && lightBack < limit)
            ++lightBack;
        while (!p.at(x + (forward + 1 + lightForward) * dx, y + (forward + 1 + lightForward) * dy) && lightForward < limit)
            ++lightForward;
        if (!near(back + forward + 1) || !near(lightBack) || !near(lightForward))
            return false;
        // and the dark ring outside the light one
        if (!p.at(x - (back + 1 + lightBack) * dx, y - (back + 1 + lightBack) * dy)
                || !p.at(x + (forward + 1 + lightForward) * dx, y + (forward + 1 + lightForward) * dy))
            return false;
        *centre = (forward - back) / 2.0;
        return true;
    };
    double bestDistance = 1e9;
    bool any = false;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (!p.at(x, y) || p.at(x - 1, y))
                continue;   // the left end of a dark run
            int run = 0;
            while (p.at(x + run, y))
                ++run;
            if (!near(run))
                continue;
            const int cx = x + run / 2;
            double dy = 0, dx = 0;
            if (!cross(cx, y, 0, 1, &dy))
                continue;
            const double cyc = y + 0.5 + dy;
            const int cy = int(cyc);
            if (!cross(cx, cy, 1, 0, &dx))
                continue;
            const Point candidate{cx + 0.5 + dx, cyc};
            const double d = distance(candidate, expected);
            if (d < bestDistance) {
                bestDistance = d;
                *found = candidate;
                any = true;
            }
        }
    }
    return any;
}

// Big codes are not flat enough for one map (lens, a curved or tilted
// screen): every alignment pattern is looked for where the map puts it,
// and each part between four of them gets a map of its own.
struct Mapper {
    Perspective whole;
    std::vector<int> lines;            // module coordinates of the anchors
    std::vector<Perspective> cells;    // (lines - 1)^2 maps, row by row

    Point map(double u, double v) const
    {
        if (cells.empty())
            return whole.map(u, v);
        const int n = int(lines.size()) - 1;
        int i = 0, j = 0;
        while (i < n - 1 && u >= lines[i + 1] + 0.5)
            ++i;
        while (j < n - 1 && v >= lines[j + 1] + 0.5)
            ++j;
        return cells[j * n + i].map(u, v);
    }

    // Starting from the finders, finds the alignment patterns ring by ring
    // (nearest first), fitting the map again to all found so far
    void refine(const Picture &p, int size, double module, const Point finders[3])
    {
        const std::vector<int> centres = alignmentCentres((size - 17) / 4);
        const int k = int(centres.size());
        if (k < 3)
            return;
        const double far = size - 3.5;
        std::vector<Point> from = {{3.5, 3.5}, {far, 3.5}, {3.5, far}};
        std::vector<Point> to = {finders[0], finders[1], finders[2]};
        std::vector<Point> anchors(k * k);
        std::vector<uint8_t> found(k * k, 0);
        Perspective current = whole;
        auto isFinder = [k](int i, int j) {
            return (i == 0 && j == 0) || (i == 0 && j == k - 1) || (i == k - 1 && j == 0);
        };
        for (int ring = 1; ring < k; ++ring) {
            for (int j = 0; j <= ring; ++j) {
                for (int i = 0; i <= ring; ++i) {
                    if (std::max(i, j) != ring || isFinder(i, j))
                        continue;
                    const double u = centres[i] + 0.5, v = centres[j] + 0.5;
                    Point at;
                    if (findAlignment(p, current.map(u, v), module, 2.5, &at)) {
                        anchors[j * k + i] = at;
                        found[j * k + i] = 1;
                        from.push_back({u, v});
                        to.push_back(at);
                    }
                }
            }
            Perspective better;
            if (better.fit(from.data(), to.data(), int(from.size())))
                current = better;
        }
        for (int j = 0; j < k; ++j) {
            for (int i = 0; i < k; ++i) {
                if (!found[j * k + i])
                    anchors[j * k + i] = current.map(centres[i] + 0.5, centres[j] + 0.5);
            }
        }
        whole = current;
        lines.clear();
        for (int c : centres)
            lines.push_back(c);
        cells.assign((k - 1) * (k - 1), Perspective());
        for (int j = 0; j + 1 < k; ++j) {
            for (int i = 0; i + 1 < k; ++i) {
                const Point cellFrom[4] = {{centres[i] + 0.5, centres[j] + 0.5}, {centres[i + 1] + 0.5, centres[j] + 0.5},
                                           {centres[i] + 0.5, centres[j + 1] + 0.5}, {centres[i + 1] + 0.5, centres[j + 1] + 0.5}};
                const Point cellTo[4] = {anchors[j * k + i], anchors[j * k + i + 1],
                                         anchors[(j + 1) * k + i], anchors[(j + 1) * k + i + 1]};
                if (!cells[j * (k - 1) + i].fit(cellFrom, cellTo))
                    cells[j * (k - 1) + i] = whole;
            }
        }
    }
};

// Reads every module at its middle; with modules of three pixels or more,
// by the 3 x 3 pixels there: a dark middle with some dark around, or most
// of them dark (noise in a photo, and dark modules that a glowing screen
// has made thin)
Grid sample(const Picture &p, const Mapper &map, int size, bool mirrored, double module)
{
    Grid g;
    g.size = size;
    g.modules.assign(size * size, 0);
    const int reach = module >= 3 ? 1 : 0;
    const int half = (2 * reach + 1) * (2 * reach + 1) / 2;
    const int some = reach ? 3 : 1;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const Point at = mirrored ? map.map(y + 0.5, x + 0.5) : map.map(x + 0.5, y + 0.5);
            const int px = int(std::floor(at.x)), py = int(std::floor(at.y));
            int dark = 0;
            for (int dy = -reach; dy <= reach; ++dy) {
                for (int dx = -reach; dx <= reach; ++dx)
                    dark += p.at(px + dx, py + dy) ? 1 : 0;
            }
            g.modules[y * size + x] = dark > half || (p.at(px, py) && dark >= some) ? 1 : 0;
        }
    }
    return g;
}

// Reads the code given its three finder patterns: top left, top right
// and bottom left
QString readSymbol(const Picture &p, const Finder &topLeft, const Finder &topRight, const Finder &bottomLeft)
{
    const double module = (topLeft.module + topRight.module + bottomLeft.module) / 3;
    const double across = distance(topLeft.centre, topRight.centre) / module;
    const double down = distance(topLeft.centre, bottomLeft.centre) / module;
    const int estimate = int(std::lround((across + down) / 2)) + 7;
    // Sizes are 4 n + 17; try the nearest first
    std::vector<int> sizes;
    const int base = ((estimate - 17 + 2) / 4) * 4 + 17;
    for (int d : {0, -4, 4, -8, 8}) {
        const int s = base + d;
        if (s >= 21 && s <= 177)
            sizes.push_back(s);
    }

    for (size_t attempt = 0; attempt < sizes.size(); ++attempt) {
        int size = sizes[attempt];
        for (int pass = 0; pass < 2; ++pass) {
            const double far = size - 3.5;
            const Point from3[3] = {{3.5, 3.5}, {far, 3.5}, {3.5, far}};
            const Point to3[3] = {topLeft.centre, topRight.centre, bottomLeft.centre};
            // An even map from the three finders, then the alignment pattern for the tilt
            const Point corner{topRight.centre.x + bottomLeft.centre.x - topLeft.centre.x,
                               topRight.centre.y + bottomLeft.centre.y - topLeft.centre.y};
            Perspective even;
            const Point from4[4] = {from3[0], from3[1], from3[2], {far, far}};
            const Point to4[4] = {to3[0], to3[1], to3[2], corner};
            if (!even.fit(from4, to4))
                return QString();
            std::vector<Mapper> maps;
            if (size >= 45) {
                Mapper local;
                local.whole = even;
                local.refine(p, size, module, to3);
                if (!local.cells.empty())
                    maps.push_back(local);
            }
            if (size > 21) {
                const double a = size - 6.5;
                Point alignment;
                if (findAlignment(p, even.map(a, a), module, 5, &alignment)) {
                    Perspective tilted;
                    const Point fromA[4] = {from3[0], from3[1], from3[2], {a, a}};
                    const Point toA[4] = {to3[0], to3[1], to3[2], alignment};
                    if (tilted.fit(fromA, toA)) {
                        Mapper plain;
                        plain.whole = tilted;
                        maps.push_back(plain);
                    }
                }
            }
            Mapper plain;
            plain.whole = even;
            maps.push_back(plain);
            int versionRead = 0;
            for (const Mapper &map : maps) {
                for (bool mirrored : {false, true}) {
                    const Grid g = sample(p, map, size, mirrored, module);
                    if (size >= 45 && pass == 0) {
                        const int version = readVersion(g);
                        if (version && version * 4 + 17 != size) {
                            versionRead = version;
                            continue;
                        }
                    }
                    const QString text = decodeGrid(g);
                    if (!text.isEmpty())
                        return text;
                }
            }
            // The version information names another size: read again at it
            if (versionRead && pass == 0)
                size = versionRead * 4 + 17;
            else
                break;
        }
    }
    return QString();
}

QString readPicture(const Picture &p)
{
    std::vector<Finder> finders = findFinders(p);
    std::sort(finders.begin(), finders.end(), [](const Finder &a, const Finder &b) { return a.hits > b.hits; });
    if (finders.size() > 12)
        finders.resize(12);

    struct Triple {
        int a, b, c;
        double score;
    };
    std::vector<Triple> triples;
    const int n = int(finders.size());
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            for (int k = j + 1; k < n; ++k) {
                const Finder *f[3] = {&finders[i], &finders[j], &finders[k]};
                double small = 1e9, large = 0;
                for (const Finder *x : f) {
                    small = std::min(small, x->module);
                    large = std::max(large, x->module);
                }
                if (large > small * 1.7)
                    continue;
                // The corner is opposite the longest side
                const double dij = distance(f[0]->centre, f[1]->centre);
                const double djk = distance(f[1]->centre, f[2]->centre);
                const double dik = distance(f[0]->centre, f[2]->centre);
                int corner, one, two;
                double hypotenuse, leg1, leg2;
                if (djk >= dij && djk >= dik) {
                    corner = i; one = j; two = k; hypotenuse = djk; leg1 = dij; leg2 = dik;
                } else if (dik >= dij && dik >= djk) {
                    corner = j; one = i; two = k; hypotenuse = dik; leg1 = dij; leg2 = djk;
                } else {
                    corner = k; one = i; two = j; hypotenuse = dij; leg1 = dik; leg2 = djk;
                }
                const double module = (small + large) / 2;
                if (std::min(leg1, leg2) < module * 12 || std::max(leg1, leg2) > module * 180)
                    continue;
                const double legs = std::min(leg1, leg2) / std::max(leg1, leg2);
                const double right = hypotenuse * hypotenuse / (leg1 * leg1 + leg2 * leg2);
                if (legs < 0.6 || right < 0.6 || right > 1.4)
                    continue;
                triples.push_back({corner, one, two, (1 - legs) + std::abs(1 - right)});
            }
        }
    }
    std::sort(triples.begin(), triples.end(), [](const Triple &a, const Triple &b) { return a.score < b.score; });
    if (triples.size() > 6)
        triples.resize(6);

    for (const Triple &t : triples) {
        const Finder &corner = finders[t.a];
        const Finder *right = &finders[t.b];
        const Finder *below = &finders[t.c];
        // With y downwards, top right then bottom left turns clockwise
        const double cross = (right->centre.x - corner.centre.x) * (below->centre.y - corner.centre.y)
                - (right->centre.y - corner.centre.y) * (below->centre.x - corner.centre.x);
        if (cross < 0)
            std::swap(right, below);
        const QString text = readSymbol(p, corner, *right, *below);
        if (!text.isEmpty())
            return text;
    }
    return QString();
}

}

namespace QrDecoder {

QString decode(const QImage &image)
{
    if (image.isNull() || image.width() < 21 || image.height() < 21)
        return QString();
    // A big picture (a photo) where the code is small is read again
    // closer to its own size
    const int longSide = std::max(image.width(), image.height());
    for (int limit : {1000, 2000}) {
        if (limit > 1000 && longSide <= 1000)
            break;
        const QImage grey = greyOf(image, limit);
        QString text = readPicture(localThreshold(grey));
        // A small code in a big picture: a closer neighbourhood
        if (text.isEmpty())
            text = readPicture(localThreshold(grey, 40));
        if (text.isEmpty())
            text = readPicture(globalThreshold(grey));
        if (text.isEmpty()) {
            // Light on dark (a code shown inverted)
            QImage inverted = grey;
            for (int y = 0; y < inverted.height(); ++y) {
                uchar *line = inverted.scanLine(y);
                for (int x = 0; x < inverted.width(); ++x)
                    line[x] = uchar(255 - line[x]);
            }
            text = readPicture(localThreshold(inverted));
        }
        if (!text.isEmpty())
            return text;
    }
    return QString();
}

QString decodeModules(const QVector<bool> &modules, int size)
{
    if (size <= 0 || modules.size() != size * size)
        return QString();
    Grid g;
    g.size = size;
    g.modules.resize(size * size);
    for (int i = 0; i < size * size; ++i)
        g.modules[i] = modules[i] ? 1 : 0;
    return decodeGrid(g);
}

}
