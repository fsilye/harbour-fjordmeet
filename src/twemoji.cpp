// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
// First written by the same author for Tooter and PixelFish (GPL-3.0-or-later);
// changed for FjordMeet, see twemoji.h.

#include "twemoji.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegExp>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QtConcurrent>
#include <zlib.h>
#include <cstring>

namespace {

const char *Version = "Twemoji 17.0.3 · Unicode 17.0 · CLDR 48";

QList<TwemojiManager::Source> defaultSources()
{
    QList<TwemojiManager::Source> sources;
    sources << TwemojiManager::Source { QUrl(QStringLiteral("https://codeload.github.com/jdecked/twemoji/tar.gz/refs/tags/v17.0.3")),
                                        "a0855654b633045ae2337537e77f1bb4361162f7fcd910e613eaab1d6d9c5fca", 5923421 };
    sources << TwemojiManager::Source { QUrl(QStringLiteral("https://www.unicode.org/Public/17.0.0/emoji/emoji-test.txt")),
                                        "1d8a944f88d7952f7ef7c5167fef3c67995bcae24543949710231b03a201acda", 669326 };
    sources << TwemojiManager::Source { QUrl(QStringLiteral("https://raw.githubusercontent.com/unicode-org/cldr-json/48.0.0/cldr-json/cldr-annotations-full/annotations/no/annotations.json")),
                                        "935f1ff2e51647369d2531a1d225c88674cea40da015a9c4e348df1b27f39c86", 406007 };
    sources << TwemojiManager::Source { QUrl(QStringLiteral("https://raw.githubusercontent.com/unicode-org/cldr-json/48.0.0/cldr-json/cldr-annotations-full/annotations/en/annotations.json")),
                                        "f22083cb86dffb63a643d5bacb5d9899f82d2fa5d388ad4f3aed72184acef505", 438314 };
    return sources;
}

// gunzip: the whole archive in memory (about 20 MB unpacked)
bool gunzip(const QByteArray &in, QByteArray *out)
{
    z_stream z;
    memset(&z, 0, sizeof(z));
    if (inflateInit2(&z, 16 + MAX_WBITS) != Z_OK)
        return false;
    z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.constData()));
    z.avail_in = in.size();
    char buffer[65536];
    int result = Z_OK;
    while (result == Z_OK) {
        z.next_out = reinterpret_cast<Bytef *>(buffer);
        z.avail_out = sizeof(buffer);
        result = inflate(&z, Z_NO_FLUSH);
        if (result != Z_OK && result != Z_STREAM_END)
            break;
        out->append(buffer, sizeof(buffer) - z.avail_out);
    }
    inflateEnd(&z);
    return result == Z_STREAM_END;
}

qint64 octal(const char *field, int length)
{
    qint64 value = 0;
    for (int i = 0; i < length && field[i]; i++) {
        if (field[i] < '0' || field[i] > '7')
            continue;
        value = value * 8 + (field[i] - '0');
    }
    return value;
}

bool writeFile(const QString &path, const QByteArray &data)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(data);
    return file.commit();
}

/*
 * Unpacks the 72x72 pictures and the graphics licence from the Twemoji
 * archive, and writes the picker's list, into a new folder. "" when it went
 * well, else what went wrong.
 */
QString unpack(QList<QByteArray> downloads, QString folder)
{
    int pickerCount = 0;
    const QByteArray picker = TwemojiManager::buildPicker(downloads.value(1), downloads.value(2),
                                                         downloads.value(3), &pickerCount);
    if (pickerCount < 1000)
        return QStringLiteral("The emoji names could not be read");

    QByteArray tar;
    if (!gunzip(downloads.value(0), &tar))
        return QStringLiteral("The download could not be unpacked");
    downloads.clear();

    QDir().mkpath(folder);
    QSaveFile pack(folder + QStringLiteral("/emoji.pack"));
    QSaveFile index(folder + QStringLiteral("/emoji.index"));
    if (!pack.open(QIODevice::WriteOnly) || !index.open(QIODevice::WriteOnly))
        return QStringLiteral("Could not write to %1").arg(folder);
    QTextStream indexOut(&index);

    const QRegExp picture(QStringLiteral("^[^/]+/assets/72x72/([0-9a-f]+(-[0-9a-f]+)*)\\.png$"));
    QString longName;   // from a pax header, for the next entry
    qint64 offset = 0;
    int count = 0;
    qint64 pos = 0;
    while (pos + 512 <= tar.size()) {
        const char *header = tar.constData() + pos;
        if (header[0] == 0)
            break;   // end of the archive
        const qint64 size = octal(header + 124, 12);
        const char type = header[156];
        const qint64 dataPos = pos + 512;
        if (size < 0 || dataPos + size > tar.size())
            return QStringLiteral("The download is broken");
        const QByteArray data = QByteArray::fromRawData(tar.constData() + dataPos, size);

        QString name;
        if (!longName.isEmpty()) {
            name = longName;
            longName.clear();
        } else {
            const QByteArray prefix(header + 345, qstrnlen(header + 345, 155));
            const QByteArray base(header, qstrnlen(header, 100));
            name = QString::fromUtf8(prefix.isEmpty() ? base : prefix + '/' + base);
        }

        if (type == 'x') {
            // pax header: "<length> path=<name>\n" records
            foreach (const QByteArray &record, data.split('\n')) {
                const int at = record.indexOf(" path=");
                if (at > 0)
                    longName = QString::fromUtf8(record.mid(at + 6));
            }
        } else if (type == '0' || type == 0) {
            if (picture.indexIn(name) == 0) {
                pack.write(data);
                indexOut << picture.cap(1) << ' ' << offset << ' ' << size << '\n';
                offset += size;
                count++;
            } else if (name.endsWith(QLatin1String("/LICENSE-GRAPHICS")) && name.count(QLatin1Char('/')) == 1) {
                writeFile(folder + QStringLiteral("/LICENSE-GRAPHICS"), data);
            }
        }
        pos = dataPos + ((size + 511) / 512) * 512;
    }

    if (count < 1000)
        return QStringLiteral("The download has no emoji");
    indexOut.flush();
    if (!pack.commit() || !index.commit() || !writeFile(folder + QStringLiteral("/picker.txt"), picker))
        return QStringLiteral("Could not write to %1").arg(folder);
    writeFile(folder + QStringLiteral("/version"), QByteArray(Version));
    return QString();
}

// CLDR annotations: emoji -> its search words
QHash<QString, QStringList> annotations(const QByteArray &json)
{
    QHash<QString, QStringList> result;
    const QJsonObject all = QJsonDocument::fromJson(json).object()
            .value(QStringLiteral("annotations")).toObject()
            .value(QStringLiteral("annotations")).toObject();
    for (auto it = all.constBegin(); it != all.constEnd(); ++it) {
        QStringList words;
        const QJsonArray list = it.value().toObject().value(QStringLiteral("default")).toArray();
        for (int i = 0; i < list.size(); i++)
            words << list.at(i).toString();
        result.insert(it.key(), words);
    }
    return result;
}

bool hasSkinTone(const QString &glyph)
{
    foreach (uint point, glyph.toUcs4())
        if (point >= 0x1f3fb && point <= 0x1f3ff)
            return true;
    return false;
}

QString clean(QString words)
{
    return words.toLower().replace(QLatin1Char('\t'), QLatin1Char(' '))
            .replace(QLatin1Char('|'), QLatin1Char(' ')).replace(QLatin1Char(':'), QLatin1Char(' '))
            .simplified();
}

} // namespace

QByteArray TwemojiManager::buildPicker(const QByteArray &emojiTest, const QByteArray &norwegian,
                                       const QByteArray &english, int *count)
{
    const QHash<QString, QStringList> no = annotations(norwegian);
    const QHash<QString, QStringList> en = annotations(english);
    const QString variant = QString(QChar(0xfe0f));
    QByteArray out;
    int lines = 0;
    int group = -1;
    int groups = 0;
    foreach (const QByteArray &raw, emojiTest.split('\n')) {
        const QString line = QString::fromUtf8(raw).trimmed();
        if (line.startsWith(QLatin1String("# group:"))) {
            const QString name = line.mid(8).trimmed();
            group = name == QLatin1String("Component") ? -1 : groups++;
            continue;
        }
        if (group < 0 || line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        // 1F600 ; fully-qualified # 😀 E1.0 grinning face
        const int semicolon = line.indexOf(QLatin1Char(';'));
        const int hash = line.indexOf(QLatin1Char('#'), semicolon);
        if (semicolon < 0 || hash < 0 || line.mid(semicolon + 1, hash - semicolon - 1).trimmed() != QLatin1String("fully-qualified"))
            continue;
        const QStringList fields = line.mid(hash + 1).trimmed().split(QLatin1Char(' '));
        if (fields.size() < 3)
            continue;
        const QString glyph = fields.at(0);
        if (hasSkinTone(glyph))
            continue;
        QStringList words;
        words << clean(QStringList(fields.mid(2)).join(QLatin1Char(' ')));
        QString bare = glyph;
        bare.remove(variant);
        foreach (const QString &word, no.value(glyph, no.value(bare)) + en.value(glyph, en.value(bare))) {
            const QString w = clean(word);
            if (!w.isEmpty() && !words.contains(w))
                words << w;
        }
        out += glyph.toUtf8() + '\t' + QByteArray::number(group) + '\t' + words.join(QLatin1Char('|')).toUtf8() + '\n';
        lines++;
    }
    if (out.endsWith('\n'))
        out.chop(1);
    if (count)
        *count = lines;
    return out;
}

TwemojiManager::TwemojiManager(QObject *parent, const QList<Source> &sources, const QString &folder)
    : QObject(parent)
    , m_sources(sources.isEmpty() ? defaultSources() : sources)
    , m_folder(folder.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                                  + QStringLiteral("/twemoji")
                                : folder)
    , m_network(new QNetworkAccessManager(this))
{
    load();
}

TwemojiManager::~TwemojiManager()
{
    unload();
}

bool TwemojiManager::installed() const
{
    QMutexLocker lock(&m_mutex);
    return m_data != nullptr;
}

QString TwemojiManager::version() const
{
    return QString::fromUtf8(Version);
}

qint64 TwemojiManager::size() const
{
    QMutexLocker lock(&m_mutex);
    return m_pack ? m_pack->size() : 0;
}

QString TwemojiManager::codes() const
{
    QMutexLocker lock(&m_mutex);
    QStringList list = m_index.keys();
    list.sort();
    return list.join(QLatin1Char(' '));
}

QString TwemojiManager::pickerData() const
{
    if (!installed())
        return QString();
    QFile file(m_folder + QStringLiteral("/picker.txt"));
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(file.readAll());
}

void TwemojiManager::load()
{
    QMutexLocker lock(&m_mutex);
    if (!QFileInfo::exists(m_folder + QStringLiteral("/picker.txt")))
        return;
    QFile index(m_folder + QStringLiteral("/emoji.index"));
    QFile *pack = new QFile(m_folder + QStringLiteral("/emoji.pack"));
    if (!index.open(QIODevice::ReadOnly) || !pack->open(QIODevice::ReadOnly)) {
        delete pack;
        return;
    }
    const uchar *data = pack->map(0, pack->size());
    if (!data) {
        delete pack;
        return;
    }
    QHash<QString, QPair<qint64, qint64> > entries;
    QTextStream in(&index);
    QString code;
    qint64 offset, size;
    while (true) {
        in >> code >> offset >> size;
        if (in.status() != QTextStream::Ok || code.isEmpty())
            break;
        if (offset >= 0 && size > 0 && offset + size <= pack->size())
            entries.insert(code, qMakePair(offset, size));
        code.clear();
    }
    if (entries.isEmpty()) {
        delete pack;
        return;
    }
    m_pack = pack;
    m_data = data;
    m_index = entries;
    m_generation++;
}

void TwemojiManager::unload()
{
    QMutexLocker lock(&m_mutex);
    m_index.clear();
    m_data = nullptr;
    delete m_pack;   // unmaps it
    m_pack = nullptr;
    m_generation++;
}

QImage TwemojiManager::image(const QString &code)
{
    QMutexLocker lock(&m_mutex);
    if (!m_data || !m_index.contains(code))
        return QImage();
    const QPair<qint64, qint64> entry = m_index.value(code);
    return QImage::fromData(m_data + entry.first, entry.second, "PNG");
}

void TwemojiManager::install()
{
    if (m_busy)
        return;
    setError(QString());
    setProgress(0);
    setBusy(true);
    m_downloads.clear();
    m_doneBytes = 0;
    m_totalBytes = 0;
    foreach (const Source &source, m_sources)
        m_totalBytes += source.expectedSize;
    next();
}

// Starts the next download, or the unpacking when all are here
void TwemojiManager::next()
{
    if (m_downloads.size() == m_sources.size()) {
        setProgress(0.9);
        // Unpacked in a new folder, which replaces the old one when it went well
        QFutureWatcher<QString> *watcher = new QFutureWatcher<QString>(this);
        connect(watcher, &QFutureWatcher<QString>::finished, this, &TwemojiManager::unpacked);
        QDir(m_folder + QStringLiteral(".new")).removeRecursively();
        const QList<QByteArray> downloads = m_downloads;
        m_downloads.clear();
        watcher->setFuture(QtConcurrent::run(unpack, downloads, m_folder + QStringLiteral(".new")));
        return;
    }
    const Source source = m_sources.at(m_downloads.size());
    QNetworkRequest request(source.url);
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    m_reply = m_network->get(request);
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this, source](qint64 received, qint64) {
        // The last tenth is for unpacking
        const qint64 done = m_doneBytes + qMin(received, source.expectedSize);
        setProgress(0.9 * done / qMax<qint64>(m_totalBytes, 1));
    });
    connect(m_reply, &QNetworkReply::finished, this, &TwemojiManager::downloaded);
}

void TwemojiManager::cancel()
{
    if (m_reply)
        m_reply->abort();
}

void TwemojiManager::downloaded()
{
    QNetworkReply *reply = m_reply;
    m_reply = nullptr;
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
        fail(reply->error() == QNetworkReply::OperationCanceledError ? QString() : reply->errorString());
        return;
    }
    const Source source = m_sources.at(m_downloads.size());
    const QByteArray data = reply->readAll();
    if (!source.sha256.isEmpty()
            && QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() != source.sha256) {
        //: Settings, emoji: a download was not the file FjordMeet expects
        fail(tr("The download was not the expected file (%1)").arg(source.url.host().isEmpty() ? source.url.fileName() : source.url.host()));
        return;
    }
    m_downloads << data;
    m_doneBytes += source.expectedSize;
    next();
}

void TwemojiManager::unpacked()
{
    QFutureWatcher<QString> *watcher = static_cast<QFutureWatcher<QString> *>(sender());
    const QString result = watcher->result();
    watcher->deleteLater();
    if (!result.isEmpty()) {
        QDir(m_folder + QStringLiteral(".new")).removeRecursively();
        fail(result);
        return;
    }
    unload();
    QDir(m_folder).removeRecursively();
    QDir().rename(m_folder + QStringLiteral(".new"), m_folder);
    load();
    setProgress(1);
    setBusy(false);
    emit installedChanged();
}

void TwemojiManager::fail(const QString &error)
{
    m_downloads.clear();
    setError(error);
    setBusy(false);
}

void TwemojiManager::remove()
{
    cancel();
    unload();
    QDir(m_folder).removeRecursively();
    QDir(m_folder + QStringLiteral(".new")).removeRecursively();
    setError(QString());
    emit installedChanged();
}

void TwemojiManager::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void TwemojiManager::setProgress(qreal progress)
{
    if (qFuzzyCompare(m_progress + 1, progress + 1))
        return;
    m_progress = progress;
    emit progressChanged();
}

void TwemojiManager::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}

TwemojiProvider::TwemojiProvider(TwemojiManager *manager)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_manager(manager)
{
}

// id: "<code>" or "<code>@<size in pixels>"
QImage TwemojiProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QString code = id.section(QLatin1Char('@'), 0, 0);
    const int pixels = id.section(QLatin1Char('@'), 1, 1).toInt();
    QImage image = m_manager->image(code);
    const QSize wanted = requestedSize.isValid() ? requestedSize : QSize(pixels, pixels);
    if (!image.isNull() && wanted.width() > 0 && wanted.height() > 0 && wanted != image.size())
        image = image.scaled(wanted, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (size)
        *size = image.size();
    return image;
}
