// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "sharedformat.h"
#include "store.h"

#include <QStringList>
#include <QVariant>

namespace SharedFormat {

static QString str(const QJsonObject &o, const char *key)
{
    return o.value(QLatin1String(key)).toVariant().toString();
}

QVariantMap item(const QJsonObject &message)
{
    QVariantMap result;
    result.insert(QStringLiteral("messageId"), message.value(QStringLiteral("id")).toVariant().toLongLong());
    result.insert(QStringLiteral("actorName"), str(message, "actorDisplayName"));
    result.insert(QStringLiteral("timestamp"), message.value(QStringLiteral("timestamp")).toVariant().toLongLong());
    result.insert(QStringLiteral("text"), Store::plainText(message));
    QString kind = QStringLiteral("other");
    const QJsonObject parameters = message.value(QStringLiteral("messageParameters")).toObject();
    for (auto it = parameters.constBegin(); it != parameters.constEnd(); ++it) {
        const QJsonObject p = it.value().toObject();
        const QString type = str(p, "type");
        if (it.key() == QStringLiteral("actor") || it.key().startsWith(QStringLiteral("mention")))
            continue;
        if (type == QStringLiteral("file")) {
            kind = QStringLiteral("file");
            QVariantMap file;
            file.insert(QStringLiteral("id"), str(p, "id"));
            file.insert(QStringLiteral("name"), str(p, "name"));
            file.insert(QStringLiteral("path"), str(p, "path"));
            file.insert(QStringLiteral("mime"), str(p, "mimetype"));
            file.insert(QStringLiteral("size"), p.value(QStringLiteral("size")).toVariant().toLongLong());
            file.insert(QStringLiteral("preview"), str(p, "preview-available") == QStringLiteral("yes"));
            result.insert(QStringLiteral("file"), file);
        } else if (type == QStringLiteral("talk-poll")) {
            kind = QStringLiteral("poll");
            result.insert(QStringLiteral("pollId"), p.value(QStringLiteral("id")).toVariant().toInt());
        } else if (type == QStringLiteral("geo-location")) {
            kind = QStringLiteral("location");
        } else if (type == QStringLiteral("deck-card")) {
            kind = QStringLiteral("deckcard");
        } else {
            continue;
        }
        result.insert(QStringLiteral("name"), str(p, "name"));
        result.insert(QStringLiteral("link"), str(p, "link"));
        break;
    }
    result.insert(QStringLiteral("kind"), kind);
    return result;
}

QVariantMap searchEntry(const QJsonObject &entry)
{
    const QJsonObject attributes = entry.value(QStringLiteral("attributes")).toObject();
    QVariantMap result;
    result.insert(QStringLiteral("messageId"), attributes.value(QStringLiteral("messageId")).toVariant().toLongLong());
    result.insert(QStringLiteral("token"), str(attributes, "conversation"));
    result.insert(QStringLiteral("timestamp"), attributes.value(QStringLiteral("timestamp")).toVariant().toLongLong());
    // Talk: title is the writer, subline the message
    result.insert(QStringLiteral("actorName"), str(entry, "title"));
    result.insert(QStringLiteral("text"), str(entry, "subline"));
    return result;
}

static QString fold(const QString &text)
{
    // Case only: å, æ and ø are letters of their own in Norwegian
    return text.toCaseFolded();
}

bool matches(const QString &text, const QString &term)
{
    const QStringList words = fold(term).split(QLatin1Char(' '), QString::SkipEmptyParts);
    if (words.isEmpty())
        return false;
    const QString haystack = fold(text);
    for (const QString &word : words) {
        if (!haystack.contains(word))
            return false;
    }
    return true;
}

}
