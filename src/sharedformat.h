// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_SHAREDFORMAT_H
#define FJORDMEET_SHAREDFORMAT_H

#include <QJsonObject>
#include <QString>
#include <QVariantMap>

// Reading shared items and search results (0.10), kept apart for the tests
namespace SharedFormat {

// A message from v1/chat/{token}/share as one item:
// {messageId, actorName, timestamp (seconds), text (plain), kind ("file",
// "poll", "location", "deckcard", "other"), name, link, pollId, file
// {id, name, path, mime, size, preview}}
QVariantMap item(const QJsonObject &message);

// An entry from the unified search (provider talk-message-current):
// {messageId, actorName, text, timestamp, token}; messageId 0 if unusable
QVariantMap searchEntry(const QJsonObject &entry);

// Every word of term is in text, whatever the case
bool matches(const QString &text, const QString &term);

}

#endif
