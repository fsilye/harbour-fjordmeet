// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_MESSAGEFORMAT_H
#define FJORDMEET_MESSAGEFORMAT_H

#include <QJsonObject>
#include <QString>

// Turns a Talk chat message into text for a QML Text with
// textFormat: Text.StyledText (fast enough for long chats; Qt 5.6 cannot
// show Markdown). The Markdown rules come from FjordBoard's markdown.js,
// moved to C++ so they run once per message and not in every delegate.
//  - {placeholders} are filled in from messageParameters: mentions in bold
//    (a mention of you also coloured), files and other objects with a link
//    as links
//  - Markdown only when the server says the message is Markdown (Talk 17
//    and newer); otherwise plain text with links and line breaks
namespace MessageFormat {

struct Colors {
    QString link = QStringLiteral("#00aaff");
    QString mention = QStringLiteral("#00aaff");
    QString secondary = QStringLiteral("#888888");
};

QString styled(const QJsonObject &message, const QString &me, const Colors &colors);

// Markdown to styled text, without placeholders. Public for tests.
QString markdown(const QString &text, const Colors &colors);

// HTML escaping for styled text
QString escape(const QString &text);

}

#endif
