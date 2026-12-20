// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
// First written by the same author for FjordTalk; licensed for FjordMeet
// under GPL-3.0-or-later by its copyright holder.

#include "richtexthelper.h"

#include <QFont>
#include <QQuickTextDocument>
#include <QRegularExpression>
#include <QStringList>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextList>

namespace {

const int HeadingProperty = QTextFormat::UserProperty + 1;
const qreal HeadingScale[] = {1.0, 1.5, 1.3, 1.15}; // none, H1, H2, H3

bool isBold(const QTextCharFormat &format)
{
    return format.fontWeight() >= QFont::Bold;
}

// **bold**, _italic_ and [links](url), with the spaces around a fragment
// kept outside the markers.
QString inlineMarkdown(const QString &text, const QTextCharFormat &format, bool inHeading)
{
    static const QRegularExpression parts(QStringLiteral("^(\\s*)(.*?)(\\s*)$"),
                                          QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch match = parts.match(text);
    QString core = match.captured(2);
    if (core.isEmpty())
        return text;
    if (format.isAnchor())
        core = QStringLiteral("[%1](%2)").arg(core, format.anchorHref());
    if (format.fontItalic())
        core = QLatin1Char('_') + core + QLatin1Char('_');
    if (isBold(format) && !inHeading)
        core = QStringLiteral("**") + core + QStringLiteral("**");
    return match.captured(1) + core + match.captured(3);
}

QString listPrefix(const QTextBlock &block)
{
    QTextList *list = block.textList();
    if (list->format().style() == QTextListFormat::ListDecimal)
        return QString::number(list->itemNumber(block) + 1) + QStringLiteral(". ");
    return QStringLiteral("- ");
}

} // namespace

RichTextHelper::RichTextHelper(QObject *parent)
    : QObject(parent)
{
}

QQuickTextDocument *RichTextHelper::document() const
{
    return m_document;
}

void RichTextHelper::setDocument(QQuickTextDocument *document)
{
    if (m_document == document)
        return;
    if (QTextDocument *old = textDocument())
        disconnect(old, nullptr, this, nullptr);
    m_document = document;
    if (QTextDocument *doc = textDocument()) {
        connect(doc, &QTextDocument::contentsChange, this, &RichTextHelper::onContentsChange);
        m_lastLength = doc->characterCount();
    }
    emit documentChanged();
}

// Typing changes the document's length before the cursor moves; only a
// cursor moved by the user picks up the formatting found there.
void RichTextHelper::setCursorPosition(int position)
{
    m_cursorPosition = position;
    const int length = textDocument() ? textDocument()->characterCount() : 0;
    const bool typed = length != m_lastLength;
    m_lastLength = length;
    if (!typed)
        readTypingFormat();
    emit formatChanged();
}

void RichTextHelper::setSelectionStart(int position)
{
    m_selectionStart = position;
    emit formatChanged();
}

void RichTextHelper::setSelectionEnd(int position)
{
    m_selectionEnd = position;
    emit formatChanged();
}

bool RichTextHelper::bold() const
{
    return hasSelection() ? isBold(formatAt(m_selectionStart + 1)) : m_typingBold;
}

bool RichTextHelper::italic() const
{
    return hasSelection() ? formatAt(m_selectionStart + 1).fontItalic() : m_typingItalic;
}

int RichTextHelper::heading() const
{
    if (!textDocument())
        return 0;
    return textDocument()->findBlock(m_cursorPosition).blockFormat()
        .property(HeadingProperty).toInt();
}

bool RichTextHelper::bulletList() const
{
    const QTextList *list = textDocument() ? selectionCursor().currentList() : nullptr;
    return list && list->format().style() != QTextListFormat::ListDecimal;
}

bool RichTextHelper::numberedList() const
{
    const QTextList *list = textDocument() ? selectionCursor().currentList() : nullptr;
    return list && list->format().style() == QTextListFormat::ListDecimal;
}

void RichTextHelper::toggleBold()
{
    const bool on = !bold();
    m_typingBold = on;
    QTextCharFormat format;
    format.setFontWeight(on ? QFont::Bold : QFont::Normal);
    mergeSelection(format);
}

void RichTextHelper::toggleItalic()
{
    const bool on = !italic();
    m_typingItalic = on;
    QTextCharFormat format;
    format.setFontItalic(on);
    mergeSelection(format);
}

void RichTextHelper::nextHeading()
{
    setHeading((heading() + 1) % 4);
}

void RichTextHelper::toggleBulletList()
{
    toggleList(QTextListFormat::ListDisc);
}

void RichTextHelper::toggleNumberedList()
{
    toggleList(QTextListFormat::ListDecimal);
}

void RichTextHelper::insertLink(int start, int end, const QString &url, const QString &text)
{
    if (!textDocument() || url.isEmpty())
        return;
    QTextCharFormat link;
    link.setAnchor(true);
    link.setAnchorHref(url);
    link.setFontUnderline(true);
    link.setForeground(m_linkColor);
    QTextCursor cursor(textDocument());
    cursor.setPosition(start);
    m_applying = true;
    if (start < end) {
        cursor.setPosition(end, QTextCursor::KeepAnchor);
        cursor.mergeCharFormat(link);
    } else {
        cursor.insertText(text.isEmpty() ? url : text, link);
        cursor.insertText(QStringLiteral(" "), QTextCharFormat()); // typing goes on unlinked
    }
    m_applying = false;
}

QString RichTextHelper::selectedText() const
{
    return textDocument() ? selectionCursor().selectedText() : QString();
}

QString RichTextHelper::toMarkdown() const
{
    QStringList lines;
    if (!textDocument())
        return QString();
    for (QTextBlock block = textDocument()->begin(); block.isValid(); block = block.next())
        lines.append(blockMarkdown(block));
    return lines.join(QLatin1Char('\n')).trimmed();
}

void RichTextHelper::setPlainText(const QString &text)
{
    if (!textDocument())
        return;
    m_applying = true;
    textDocument()->setPlainText(text);
    m_applying = false;
    m_typingBold = m_typingItalic = false;
    emit formatChanged();
}

QString RichTextHelper::toPlainText() const
{
    return textDocument() ? textDocument()->toPlainText() : QString();
}

QTextDocument *RichTextHelper::textDocument() const
{
    return m_document ? m_document->textDocument() : nullptr;
}

QTextCursor RichTextHelper::selectionCursor() const
{
    QTextCursor cursor(textDocument());
    const int last = textDocument()->characterCount() - 1;
    cursor.setPosition(qBound(0, hasSelection() ? m_selectionStart : m_cursorPosition, last));
    if (hasSelection())
        cursor.setPosition(qBound(0, m_selectionEnd, last), QTextCursor::KeepAnchor);
    return cursor;
}

bool RichTextHelper::hasSelection() const
{
    return m_selectionEnd > m_selectionStart;
}

// New text takes the typing format (bold / italic chosen in the toolbar).
void RichTextHelper::onContentsChange(int position, int removed, int added)
{
    Q_UNUSED(removed)
    if (m_applying || added <= 0)
        return;
    QTextCharFormat format;
    format.setFontWeight(m_typingBold || heading() > 0 ? QFont::Bold : QFont::Normal);
    format.setFontItalic(m_typingItalic);
    QTextCursor cursor(textDocument());
    cursor.setPosition(position);
    cursor.setPosition(qMin(position + added, textDocument()->characterCount() - 1),
                       QTextCursor::KeepAnchor);
    m_applying = true;
    cursor.mergeCharFormat(format);
    m_applying = false;
}

void RichTextHelper::readTypingFormat()
{
    const QTextCharFormat format = formatAt(m_cursorPosition);
    m_typingBold = isBold(format);
    m_typingItalic = format.fontItalic();
}

// The format of the character before position, as typing would continue it.
QTextCharFormat RichTextHelper::formatAt(int position) const
{
    if (!textDocument())
        return QTextCharFormat();
    QTextCursor cursor(textDocument());
    cursor.setPosition(qBound(0, position, textDocument()->characterCount() - 1));
    return cursor.charFormat();
}

void RichTextHelper::mergeSelection(const QTextCharFormat &format)
{
    if (textDocument() && hasSelection()) {
        QTextCursor cursor = selectionCursor();
        m_applying = true;
        cursor.mergeCharFormat(format);
        m_applying = false;
    }
    emit formatChanged();
}

void RichTextHelper::setHeading(int level)
{
    if (!textDocument())
        return;
    const QTextCursor selection = selectionCursor();
    QTextCursor cursor(textDocument());
    m_applying = true;
    cursor.beginEditBlock();
    QTextBlock block = textDocument()->findBlock(selection.selectionStart());
    const QTextBlock last = textDocument()->findBlock(selection.selectionEnd());
    for (; block.isValid() && block.blockNumber() <= last.blockNumber(); block = block.next())
        applyHeading(cursor, block, level);
    cursor.endEditBlock();
    m_applying = false;
    emit formatChanged();
}

void RichTextHelper::applyHeading(QTextCursor &cursor, const QTextBlock &block, int level)
{
    QTextBlockFormat blockFormat = block.blockFormat();
    blockFormat.setProperty(HeadingProperty, level);
    cursor.setPosition(block.position());
    cursor.setBlockFormat(blockFormat);
    cursor.setPosition(block.position() + block.length() - 1, QTextCursor::KeepAnchor);
    QTextCharFormat chars;
    chars.setProperty(QTextFormat::FontPixelSize, qRound(m_baseFontSize * HeadingScale[level]));
    chars.setFontWeight(level > 0 ? QFont::Bold : QFont::Normal);
    cursor.mergeCharFormat(chars);
}

void RichTextHelper::toggleList(int style)
{
    if (!textDocument())
        return;
    QTextCursor cursor = selectionCursor();
    QTextList *list = cursor.currentList();
    m_applying = true;
    if (list && list->format().style() == style) {
        for (QTextBlock block = textDocument()->findBlock(cursor.selectionStart());
             block.isValid() && block.position() <= cursor.selectionEnd(); block = block.next()) {
            if (QTextList *own = block.textList())
                own->remove(block);
            QTextCursor blockCursor(block);
            QTextBlockFormat format = blockCursor.blockFormat();
            format.setIndent(0);
            blockCursor.setBlockFormat(format);
        }
    } else {
        QTextListFormat format;
        format.setStyle(static_cast<QTextListFormat::Style>(style));
        format.setIndent(1);
        if (list)
            list->setFormat(format);
        else
            cursor.createList(format);
    }
    m_applying = false;
    emit formatChanged();
}

QString RichTextHelper::blockMarkdown(const QTextBlock &block) const
{
    const int level = block.blockFormat().property(HeadingProperty).toInt();
    QString line;
    if (block.textList())
        line = listPrefix(block);
    else if (level > 0)
        line = QString(level, QLatin1Char('#')) + QLatin1Char(' ');
    for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
        const QTextFragment fragment = it.fragment();
        if (fragment.isValid())
            line += inlineMarkdown(fragment.text(), fragment.charFormat(), level > 0);
    }
    return line.replace(QChar::LineSeparator, QLatin1Char('\n'));
}
