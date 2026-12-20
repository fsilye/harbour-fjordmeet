// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for message formatting (src/messageformat.cpp). Run with tools/run-tests.sh.

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>
#include "messageformat.h"
static int fails = 0;
static void check(bool ok, const QString &got, int line) {
    if (!ok) { printf("FAIL line %d: got %s\n", line, qPrintable(got)); ++fails; } else printf("ok   line %d\n", line);
}
#define SAME(a, b) do { const QString _g = (a); check(_g == QString::fromUtf8(b), _g, __LINE__); } while (0)
#define HAS(a, b) do { const QString _g = (a); check(_g.contains(QString::fromUtf8(b)), _g, __LINE__); } while (0)
static QJsonObject obj(const char *j) { return QJsonDocument::fromJson(QByteArray(j)).object(); }
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    MessageFormat::Colors c;
    c.link = QStringLiteral("#L"); c.mention = QStringLiteral("#M"); c.secondary = QStringLiteral("#S");
    const QString me = QStringLiteral("frank");
    using MessageFormat::markdown;
    using MessageFormat::styled;

    SAME(markdown(QStringLiteral("**fet** og *kursiv* og ~~borte~~"), c), "<b>fet</b> og <i>kursiv</i> og <s>borte</s>");
    SAME(markdown(QStringLiteral("a < b & `x<y` "), c), "a &lt; b &amp; <tt>x&lt;y</tt>");
    SAME(markdown(QStringLiteral("se https://example.org/a."), c), "se <a href=\"https://example.org/a\"><font color=\"#L\">https://example.org/a</font></a>.");
    SAME(markdown(QStringLiteral("[her](https://x.org)"), c), "<a href=\"https://x.org\"><font color=\"#L\">her</font></a>");
    SAME(markdown(QStringLiteral("en\nto\n\ntre"), c), "en<br>to<br>tre");
    SAME(markdown(QStringLiteral("- a\n- b"), c), "<ul><li>a</li><li>b</li></ul>");
    SAME(markdown(QStringLiteral("```\n**ikke**\n```"), c), "<pre>**ikke**</pre>");
    SAME(markdown(QStringLiteral("> sitat"), c), "<font color=\"#S\">▎ <i>sitat</i></font>");
    SAME(markdown(QStringLiteral("- [x] ferdig"), c), "☑ ferdig");
    SAME(markdown(QStringLiteral("snake_case_name og 2*3*4"), c), "snake_case_name og 2*3*4");

    // Mentions: of me coloured, of others bold
    SAME(styled(obj(R"({"message":"{mention-user1} og {mention-user2}","markdown":true,
        "messageParameters":{"mention-user1":{"type":"user","id":"frank","name":"Frank"},
                             "mention-user2":{"type":"user","id":"kari","name":"Kari <K>"}}})"), me, c),
         "<b><font color=\"#M\">@Frank</font></b> og <b>@Kari &lt;K&gt;</b>");
    // @all mentions the user too
    HAS(styled(obj(R"({"message":"{mention-call1} møte!","markdown":true,
        "messageParameters":{"mention-call1":{"type":"call","id":"tok","name":"Prosjekt"}}})"), me, c),
        "<font color=\"#M\">@Prosjekt</font>");
    // Files as links; Markdown around placeholders
    SAME(styled(obj(R"({"message":"**se** {file}","markdown":true,
        "messageParameters":{"file":{"type":"file","name":"a_b_c.png","link":"https://x/f/1"}}})"), me, c),
         "<b>se</b> <a href=\"https://x/f/1\"><font color=\"#L\">📎 a_b_c.png</font></a>");
    // Not Markdown: plain, with links and line breaks
    SAME(styled(obj(R"({"message":"**ikke fet**\nhttps://x.org","messageParameters":[]})"), me, c),
         "**ikke fet**<br><a href=\"https://x.org\"><font color=\"#L\">https://x.org</font></a>");
    // System messages are never Markdown
    SAME(styled(obj(R"({"message":"{actor} added _{user}_","systemMessage":"user_added","markdown":true,
        "messageParameters":{"actor":{"type":"user","id":"kari","name":"Kari"},"user":{"type":"user","id":"ola","name":"Ola"}}})"), me, c),
         "<b>Kari</b> added _<b>Ola</b>_");
    // Unknown placeholders stay
    SAME(styled(obj(R"({"message":"{ukjent}","messageParameters":[]})"), me, c), "{ukjent}");

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails;
}
