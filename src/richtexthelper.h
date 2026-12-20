// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
// First written by the same author for FjordTalk; licensed for FjordMeet
// under GPL-3.0-or-later by its copyright holder.

#ifndef FJORDMEET_RICHTEXTHELPER_H
#define FJORDMEET_RICHTEXTHELPER_H

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QQuickTextDocument>
#include <QTextCharFormat>
#include <QTextCursor>

class QTextBlock;
class QTextDocument;

// What-you-see-is-what-you-get formatting for a QML TextEdit with
// textFormat RichText (the rich text editor of the chat), and the
// conversion of its content to Markdown (Talk reads the same).
//
// Bold and italic apply to the selection, or - without one - to what the
// user types next, as in a word processor. Headings (levels 1-3) and
// lists apply to the paragraphs of the selection or cursor. Bind
// cursorPosition, selectionStart and selectionEnd to the TextEdit's.
// QML type: FjordMeet 1.0 RichTextHelper.
class RichTextHelper : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QQuickTextDocument *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(int cursorPosition MEMBER m_cursorPosition WRITE setCursorPosition)
    Q_PROPERTY(int selectionStart MEMBER m_selectionStart WRITE setSelectionStart)
    Q_PROPERTY(int selectionEnd MEMBER m_selectionEnd WRITE setSelectionEnd)
    // Pixel size of normal text; headings are larger.
    Q_PROPERTY(int baseFontSize MEMBER m_baseFontSize)
    Q_PROPERTY(QColor linkColor MEMBER m_linkColor)
    // The formatting at the cursor, for the toolbar buttons.
    Q_PROPERTY(bool bold READ bold NOTIFY formatChanged)
    Q_PROPERTY(bool italic READ italic NOTIFY formatChanged)
    Q_PROPERTY(int heading READ heading NOTIFY formatChanged)
    Q_PROPERTY(bool bulletList READ bulletList NOTIFY formatChanged)
    Q_PROPERTY(bool numberedList READ numberedList NOTIFY formatChanged)

public:
    explicit RichTextHelper(QObject *parent = nullptr);

    QQuickTextDocument *document() const;
    void setDocument(QQuickTextDocument *document);
    void setCursorPosition(int position);
    void setSelectionStart(int position);
    void setSelectionEnd(int position);

    bool bold() const;
    bool italic() const;
    int heading() const;
    bool bulletList() const;
    bool numberedList() const;

    Q_INVOKABLE void toggleBold();
    Q_INVOKABLE void toggleItalic();
    // 1 -> 2 -> 3 -> none -> 1 for the current paragraph(s).
    Q_INVOKABLE void nextHeading();
    Q_INVOKABLE void toggleBulletList();
    Q_INVOKABLE void toggleNumberedList();
    // Makes the given range a link; an empty range inserts text (or the
    // address) as a link at that position.
    Q_INVOKABLE void insertLink(int start, int end, const QString &url, const QString &text);
    Q_INVOKABLE QString selectedText() const;
    Q_INVOKABLE QString toMarkdown() const;
    // Replaces the content with plain text (switching editors).
    Q_INVOKABLE void setPlainText(const QString &text);
    Q_INVOKABLE QString toPlainText() const;

signals:
    void documentChanged();
    void formatChanged();

private:
    QTextDocument *textDocument() const;
    QTextCursor selectionCursor() const;
    bool hasSelection() const;
    void onContentsChange(int position, int removed, int added);
    void readTypingFormat();
    QTextCharFormat formatAt(int position) const;
    void mergeSelection(const QTextCharFormat &format);
    void setHeading(int level);
    void applyHeading(QTextCursor &cursor, const QTextBlock &block, int level);
    void toggleList(int style);
    QString blockMarkdown(const QTextBlock &block) const;

    QPointer<QQuickTextDocument> m_document;
    int m_cursorPosition = 0;
    int m_selectionStart = 0;
    int m_selectionEnd = 0;
    int m_baseFontSize = 28;
    QColor m_linkColor;
    bool m_typingBold = false;
    bool m_typingItalic = false;
    bool m_applying = false; // our own changes are not "typing"
    int m_lastLength = 0;    // tells typing from moving the cursor
};

#endif // FJORDMEET_RICHTEXTHELPER_H
