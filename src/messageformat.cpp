// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "messageformat.h"

#include <QRegularExpression>
#include <QStringList>
#include <functional>

namespace MessageFormat {

namespace {
const QChar CodeMark(0x0003);
const QChar LinkMark(0x0001);
const QChar ParamMark(0x0002);

// Replaces each match of pattern with what replacement returns
QString replace(const QString &text, const QRegularExpression &pattern,
                const std::function<QString(const QRegularExpressionMatch &)> &replacement)
{
    QString result;
    int last = 0;
    QRegularExpressionMatchIterator it = pattern.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        result += text.midRef(last, match.capturedStart() - last);
        result += replacement(match);
        last = match.capturedEnd();
    }
    result += text.midRef(last);
    return result;
}

QString token(QChar mark, int index)
{
    return mark + QString::number(index) + mark;
}

QString restore(const QString &text, QChar mark, const QStringList &values)
{
    const QRegularExpression pattern(QString(mark) + QStringLiteral("(\\d+)") + QString(mark));
    return replace(text, pattern, [&values](const QRegularExpressionMatch &m) {
        const int i = m.captured(1).toInt();
        return i < values.size() ? values.at(i) : QString();
    });
}

QString anchor(const QString &url, const QString &html, const Colors &colors)
{
    return QStringLiteral("<a href=\"%1\"><font color=\"%2\">%3</font></a>")
            .arg(escape(url), colors.link, html);
}

// Bare links in plain text, kept apart so escaping leaves them alone
QString linkify(QString text, QStringList &links, const Colors &colors)
{
    static const QRegularExpression angle(QStringLiteral("<(https?://[^>\\s]+)>"));
    static const QRegularExpression bare(QStringLiteral(
            "(^|[\\s(])(https?://[^\\s<)]+[^\\s<).,;:!?'\"])"));
    text = replace(text, angle, [&](const QRegularExpressionMatch &m) {
        links << anchor(m.captured(1), escape(m.captured(1)), colors);
        return token(LinkMark, links.size() - 1);
    });
    return replace(text, bare, [&](const QRegularExpressionMatch &m) {
        links << anchor(m.captured(2), escape(m.captured(2)), colors);
        return m.captured(1) + token(LinkMark, links.size() - 1);
    });
}

// Inline formatting: code, links, bold, italic, strike-through
QString inlineMarkdown(QString text, const Colors &colors)
{
    QStringList codes;
    static const QRegularExpression code(QStringLiteral("`([^`]+)`"));
    text = replace(text, code, [&](const QRegularExpressionMatch &m) {
        codes << QStringLiteral("<tt>") + escape(m.captured(1)) + QStringLiteral("</tt>");
        return token(CodeMark, codes.size() - 1);
    });
    QStringList links;
    static const QRegularExpression image(QStringLiteral("!\\[([^\\]]*)\\]\\(([^)\\s]+)(?:\\s+\"[^\"]*\")?\\)"));
    static const QRegularExpression link(QStringLiteral("\\[([^\\]]+)\\]\\(([^)\\s]+)(?:\\s+\"[^\"]*\")?\\)"));
    text = replace(text, image, [&](const QRegularExpressionMatch &m) {
        const QString label = m.captured(1).isEmpty() ? m.captured(2) : m.captured(1);
        links << anchor(m.captured(2), escape(label), colors);
        return token(LinkMark, links.size() - 1);
    });
    text = replace(text, link, [&](const QRegularExpressionMatch &m) {
        links << anchor(m.captured(2), inlineMarkdown(m.captured(1), colors), colors);
        return token(LinkMark, links.size() - 1);
    });
    text = linkify(text, links, colors);

    text = escape(text);
    static const QRegularExpression bold1(QStringLiteral("\\*\\*([^*]+)\\*\\*"));
    static const QRegularExpression bold2(QStringLiteral("__([^_]+)__"));
    static const QRegularExpression italic1(QStringLiteral("(^|[^*\\w])\\*([^*\\s][^*]*?)\\*(?!\\w)"));
    static const QRegularExpression italic2(QStringLiteral("(^|[^_\\w])_([^_\\s][^_]*?)_(?!\\w)"));
    static const QRegularExpression strike(QStringLiteral("~~([^~]+)~~"));
    text.replace(bold1, QStringLiteral("<b>\\1</b>"));
    text.replace(bold2, QStringLiteral("<b>\\1</b>"));
    text.replace(italic1, QStringLiteral("\\1<i>\\2</i>"));
    text.replace(italic2, QStringLiteral("\\1<i>\\2</i>"));
    text.replace(strike, QStringLiteral("<s>\\1</s>"));

    text = restore(text, LinkMark, links);
    return restore(text, CodeMark, codes);
}
}

QString escape(const QString &text)
{
    QString result = text;
    result.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    result.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    result.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    result.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
    return result;
}

QString markdown(const QString &source, const Colors &colors)
{
    QString normalized = source;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    const QStringList lines = normalized.split(QLatin1Char('\n'));
    QString html;
    QStringList paragraph;
    QStringList listStack;

    static const QRegularExpression fencePattern(QStringLiteral("^\\s*(```|~~~)"));
    static const QRegularExpression headingPattern(QStringLiteral("^(#{1,6})\\s+(.*?)\\s*#*\\s*$"));
    static const QRegularExpression rulePattern(QStringLiteral("^\\s*([-*_])(\\s*\\1){2,}\\s*$"));
    static const QRegularExpression quotePattern(QStringLiteral("^\\s*>\\s?(.*)$"));
    static const QRegularExpression listPattern(QStringLiteral("^(\\s*)([-*+]|\\d+[.)])\\s+(.*)$"));
    static const QRegularExpression checkPattern(QStringLiteral("^\\[([ xX])\\]\\s*(.*)$"));
    static const QRegularExpression indented(QStringLiteral("^\\s+"));

    auto closeParagraph = [&]() {
        if (!paragraph.isEmpty()) {
            QStringList parts;
            for (const QString &line : paragraph)
                parts << inlineMarkdown(line, colors);
            // Paragraphs as line breaks: <p> adds too much space in a chat bubble
            if (!html.isEmpty() && !html.endsWith(QStringLiteral("<br>")))
                html += QStringLiteral("<br>");
            html += parts.join(QStringLiteral("<br>")) + QStringLiteral("<br>");
            paragraph.clear();
        }
    };
    auto closeLists = [&]() {
        while (!listStack.isEmpty())
            html += QStringLiteral("</") + listStack.takeLast() + QStringLiteral(">");
    };

    for (int i = 0; i < lines.size(); ++i) {
        const QString &line = lines.at(i);

        if (fencePattern.match(line).hasMatch()) {
            closeParagraph();
            closeLists();
            const QString fence = line.trimmed().left(3);
            QStringList code;
            for (++i; i < lines.size() && !lines.at(i).trimmed().startsWith(fence); ++i)
                code << lines.at(i);
            html += QStringLiteral("<pre>") + escape(code.join(QLatin1Char('\n'))) + QStringLiteral("</pre>");
            continue;
        }
        if (line.trimmed().isEmpty()) {
            closeParagraph();
            closeLists();
            continue;
        }
        QRegularExpressionMatch m = headingPattern.match(line);
        if (m.hasMatch()) {
            closeParagraph();
            closeLists();
            html += QStringLiteral("<b>") + inlineMarkdown(m.captured(2), colors) + QStringLiteral("</b><br>");
            continue;
        }
        if (rulePattern.match(line).hasMatch()) {
            closeParagraph();
            closeLists();
            html += QStringLiteral("<font color=\"%1\">――――――</font><br>").arg(colors.secondary);
            continue;
        }
        m = quotePattern.match(line);
        if (m.hasMatch()) {
            closeParagraph();
            closeLists();
            html += QStringLiteral("<font color=\"%1\">▎ <i>%2</i></font><br>")
                    .arg(colors.secondary, inlineMarkdown(m.captured(1), colors));
            continue;
        }
        m = listPattern.match(line);
        if (m.hasMatch()) {
            closeParagraph();
            const QRegularExpressionMatch check = checkPattern.match(m.captured(3));
            QString indent = m.captured(1);
            indent.replace(QLatin1Char('\t'), QStringLiteral("    "));
            if (check.hasMatch()) {
                closeLists();
                html += QString(indent.size() / 2 * 2, QChar(0x00a0))
                        + (check.captured(1) == QStringLiteral(" ") ? QStringLiteral("☐ ") : QStringLiteral("☑ "))
                        + inlineMarkdown(check.captured(2), colors) + QStringLiteral("<br>");
                continue;
            }
            const QString tag = m.captured(2).at(0).isDigit() ? QStringLiteral("ol") : QStringLiteral("ul");
            const int depth = indent.size() / 2 + 1;
            while (listStack.size() > depth)
                html += QStringLiteral("</") + listStack.takeLast() + QStringLiteral(">");
            while (listStack.size() < depth) {
                html += QStringLiteral("<") + tag + QStringLiteral(">");
                listStack << tag;
            }
            html += QStringLiteral("<li>") + inlineMarkdown(m.captured(3), colors) + QStringLiteral("</li>");
            continue;
        }
        if (!listStack.isEmpty() && indented.match(line).hasMatch()) {
            if (html.endsWith(QStringLiteral("</li>"))) {
                html.chop(5);
                html += QStringLiteral("<br>") + inlineMarkdown(line.trimmed(), colors) + QStringLiteral("</li>");
            }
            continue;
        }
        closeLists();
        paragraph << line.trimmed();
    }
    closeParagraph();
    closeLists();
    while (html.endsWith(QStringLiteral("<br>")))
        html.chop(4);
    return html;
}

QString styled(const QJsonObject &message, const QString &me, const Colors &colors)
{
    const QString text = message.value(QStringLiteral("message")).toString();
    const QJsonObject parameters = message.value(QStringLiteral("messageParameters")).toObject();
    const bool isMarkdown = message.value(QStringLiteral("markdown")).toBool(false)
            && message.value(QStringLiteral("systemMessage")).toString().isEmpty();

    // The placeholders first, kept apart so Markdown and escaping leave them alone
    QStringList params;
    static const QRegularExpression placeholder(QStringLiteral("\\{([a-zA-Z0-9_-]+)\\}"));
    const QString withTokens = replace(text, placeholder, [&](const QRegularExpressionMatch &m) {
        const QJsonObject p = parameters.value(m.captured(1)).toObject();
        const QString name = p.value(QStringLiteral("name")).toString();
        if (p.isEmpty() || name.isEmpty())
            return m.captured(0);
        const QString type = p.value(QStringLiteral("type")).toString();
        const QString id = p.value(QStringLiteral("id")).toString();
        const QString link = p.value(QStringLiteral("link")).toString();
        const bool mention = m.captured(1).startsWith(QStringLiteral("mention"));
        QString html;
        if (type == QStringLiteral("user") || type == QStringLiteral("guest")
                || type == QStringLiteral("call") || type == QStringLiteral("user-group")
                || type == QStringLiteral("circle") || type == QStringLiteral("federated_user")) {
            const QString shown = (mention ? QStringLiteral("@") : QString()) + escape(name);
            const bool isMe = (type == QStringLiteral("user") && id == me) || type == QStringLiteral("call");
            html = isMe && mention
                    ? QStringLiteral("<b><font color=\"%1\">%2</font></b>").arg(colors.mention, shown)
                    : QStringLiteral("<b>%1</b>").arg(shown);
        } else if (type == QStringLiteral("file")) {
            html = link.isEmpty() ? QStringLiteral("<b>📎 %1</b>").arg(escape(name))
                                  : anchor(link, QStringLiteral("📎 ") + escape(name), colors);
        } else if (!link.isEmpty()) {
            html = anchor(link, escape(name), colors);
        } else {
            html = QStringLiteral("<b>%1</b>").arg(escape(name));
        }
        params << html;
        return token(ParamMark, params.size() - 1);
    });

    QString html;
    if (isMarkdown) {
        html = markdown(withTokens, colors);
    } else {
        QStringList links;
        html = escape(linkify(withTokens, links, colors));
        html = restore(html, LinkMark, links);
        html.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        html.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    }
    return restore(html, ParamMark, params);
}

}
