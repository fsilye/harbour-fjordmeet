// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
// First written by the same author for FjordTalk; licensed for FjordMeet
// under GPL-3.0-or-later by its copyright holder.
// Changed for FjordMeet: the attach button on the left, the microphone for
// voice messages, the length limit, @ suggestions by the chat page, and the
// emoji button only when emoji are on in Settings (0.12.1).

/*!
    ChatInput - where a chat message is written: a text box three lines
    high (it scrolls beyond that), the attach button on its left and the
    send button (or the microphone, when it is empty) on its right. In rich
    mode (setRich(true)) it is a what-you-see-is-what-you-get editor, and a
    row of buttons sits right above the text box: H (heading 1, 2, 3), B, I,
    link, bulleted list and numbered list. The message is sent as Markdown.
    In simple mode the text is sent as typed. With canEmoji the row has an
    emoji button at its end, also in simple mode (then alone).

    Properties:
        rich (bool, read-only)    - the rich text editor is on.
        hasText (bool, read-only) - there is more than white space.
        textLength (int, read-only) - the length of what would be sent.
        cursorPosition (int, read-only), focused (bool, read-only)
        canAttach, canRecord (bool) - show the clip, and the microphone
                                    when the box is empty.
        canSend (bool)            - e.g. false when the text is too long.
        canEmoji (bool)           - show the emoji button.
        hasAttachment (bool)      - something waits to be sent with the text:
                                    send works also with an empty box.
        placeholderText, label (string) - label: shown below, e.g. "Too long".

    Signals:
        sendRequested(string text) - Markdown in rich mode.
        attachRequested(), micRequested(), linkRequested(), emojiRequested()
        changed()                  - the text, the cursor or the focus moved
                                     (for @ suggestions).

    Functions:
        setRich(on)          - switches editors, keeping the text (rich ->
                               simple turns the formatting into Markdown).
        content()            - the text as it would be sent.
        plainText()          - the text without formatting.
        setText(text), clear(), focusEditor()
        insertLink(url, text) - at the cursor, remembered by requestLink().
        insertEmoji(glyph)   - at the cursor, remembered by requestEmoji().
        replaceBefore(count, text) - replaces the count characters before
                               the cursor (the "@na" being completed).
*/
import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

Column {
    id: root

    readonly property bool rich: editorState.rich
    readonly property bool hasText: editor.length > 0 && plainText().trim().length > 0
    readonly property int textLength: editorState.textLength
    readonly property int cursorPosition: editor.cursorPosition
    readonly property bool focused: editor.activeFocus
    property bool canAttach
    property bool canRecord
    property bool canSend: true
    property bool canEmoji
    property bool hasAttachment: false
    readonly property bool sendable: (hasText || hasAttachment) && canSend
    property string placeholderText
    property string label

    signal sendRequested(string text)
    signal attachRequested()
    signal micRequested()
    signal linkRequested()
    signal emojiRequested()
    signal changed()

    function plainText() {
        return editor.getText(0, editor.length)
    }

    function markdown() {
        var text = helper.toMarkdown()
        return text.length > 0 || !hasText ? text : plainText()
    }

    function content() {
        return rich ? markdown() : editor.text
    }

    function setRich(on) {
        if (on === editorState.rich)
            return
        var text = on ? editor.text : markdown()
        editorState.rich = on
        if (on)
            helper.setPlainText(text)
        else
            editor.text = text
        editor.cursorPosition = editor.length
    }

    function setText(text) {
        if (rich)
            helper.setPlainText(text)
        else
            editor.text = text
        editor.cursorPosition = editor.length
    }

    function clear() {
        editor.text = ""
    }

    function focusEditor() {
        editor.forceActiveFocus()
    }

    function commit() {
        if (editor.inputMethodComposing)
            Qt.inputMethod.commit()
    }

    function requestLink() {
        commit()
        editorState.linkPosition = editor.cursorPosition
        linkRequested()
    }

    function insertLink(url, text) {
        if (rich)
            helper.insertLink(editorState.linkPosition, editorState.linkPosition, url, text)
        editor.forceActiveFocus()
    }

    function requestEmoji() {
        commit()
        editorState.emojiPosition = editor.cursorPosition
        emojiRequested()
    }

    function insertEmoji(glyph) {
        var at = Math.min(editorState.emojiPosition, editor.length)
        insertPlain(at, glyph)
        editor.cursorPosition = at + glyph.length
        editor.forceActiveFocus()
    }

    // Plain text to put in, escaped for the rich editor, which reads HTML
    function insertPlain(position, text) {
        editor.insert(position, rich ? text.replace(/&/g, "&amp;").replace(/</g, "&lt;")
                                           .replace(/>/g, "&gt;")
                                     : text)
    }

    function replaceBefore(count, text) {
        commit()
        var end = editor.cursorPosition
        var start = Math.max(0, end - count)
        editor.remove(start, end)
        insertPlain(start, text)
        editor.cursorPosition = start + text.length
    }

    function send() {
        commit()
        if (sendable)
            sendRequested(content())
    }

    spacing: Theme.paddingSmall

    QtObject {
        id: editorState

        property bool rich
        property int linkPosition
        property int emojiPosition
        property int textLength
    }

    RichTextHelper {
        id: helper

        document: editorState.rich ? editor.textDocument : null
        cursorPosition: editor.cursorPosition
        selectionStart: editor.selectionStart
        selectionEnd: editor.selectionEnd
        baseFontSize: editor.font.pixelSize
        linkColor: Theme.highlightColor
    }

    // The formatting buttons, one after the other right above the text box;
    // they shrink to fit a narrow screen. The emoji button comes last, and
    // is alone in simple mode.
    Row {
        id: toolbar

        readonly property real buttonSize: Math.min(Theme.itemSizeSmall, width / (root.canEmoji ? 7 : 6))

        x: Theme.horizontalPageMargin - Theme.paddingSmall
        width: parent.width - 2 * x
        height: visible ? buttonSize : 0
        visible: editorState.rich || root.canEmoji

        FormatButton {
            visible: editorState.rich
            width: toolbar.buttonSize
            text: helper.heading > 0 ? "H" + helper.heading : "H"
            bold: true
            checked: helper.heading > 0
            onClicked: helper.nextHeading()
        }

        FormatButton {
            visible: editorState.rich
            width: toolbar.buttonSize
            text: "B"
            bold: true
            checked: helper.bold
            onClicked: helper.toggleBold()
        }

        FormatButton {
            visible: editorState.rich
            width: toolbar.buttonSize
            text: "I"
            italic: true
            checked: helper.italic
            onClicked: helper.toggleItalic()
        }

        FormatButton {
            visible: editorState.rich
            width: toolbar.buttonSize
            iconSource: "image://theme/icon-m-link"
            onClicked: root.requestLink()
        }

        FormatButton {
            visible: editorState.rich
            width: toolbar.buttonSize
            text: "•"
            bold: true
            checked: helper.bulletList
            onClicked: helper.toggleBulletList()
        }

        FormatButton {
            visible: editorState.rich
            width: toolbar.buttonSize
            text: "1."
            checked: helper.numberedList
            onClicked: helper.toggleNumberedList()
        }
        FormatButton {
            visible: root.canEmoji
            width: toolbar.buttonSize
            smiley: true
            onClicked: root.requestEmoji()
        }
    }

    Item {
        width: parent.width
        height: box.height

        // Outside the box, on its left, so it is easy to hit
        IconButton {
            id: attachButton

            visible: root.canAttach
            x: Theme.horizontalPageMargin - Theme.paddingMedium
            anchors.verticalCenter: box.verticalCenter
            width: visible ? Theme.itemSizeSmall : 0
            height: Theme.itemSizeSmall
            icon.source: "image://theme/icon-m-attach"
            onClicked: root.attachRequested()
        }

        Rectangle {
            id: box

            anchors.left: attachButton.visible ? attachButton.right : parent.left
            anchors.leftMargin: attachButton.visible ? Theme.paddingSmall : Theme.horizontalPageMargin
            anchors.right: sendButton.left
            anchors.rightMargin: Theme.paddingSmall
            height: 3 * probe.height + 2 * Theme.paddingMedium
            radius: Theme.paddingMedium
            color: Theme.rgba(Theme.primaryColor, 0.08)
            border.width: editor.activeFocus ? 2 : 0
            border.color: Theme.highlightColor

            Text {
                id: probe // the height of one line

                text: "Ag"
                font: editor.font
                visible: false
            }

            Flickable {
                id: flick

                function ensureVisible(r) {
                    if (contentY >= r.y)
                        contentY = r.y
                    else if (contentY + height <= r.y + r.height)
                        contentY = r.y + r.height - height
                }

                anchors.fill: parent
                anchors.margins: Theme.paddingMedium
                contentWidth: width
                contentHeight: editor.paintedHeight
                clip: true
                flickableDirection: Flickable.VerticalFlick
                // Only when there is more to see: else a drag on the box goes
                // to the page, which opens the push-up menu.
                interactive: contentHeight > height

                TextEdit {
                    id: editor

                    width: flick.width
                    wrapMode: TextEdit.Wrap
                    textFormat: editorState.rich ? TextEdit.RichText : TextEdit.PlainText
                    font.pixelSize: Theme.fontSizeMedium
                    font.family: Theme.fontFamily
                    color: Theme.primaryColor
                    selectionColor: Theme.rgba(Theme.highlightColor, 0.4)
                    selectedTextColor: Theme.highlightColor
                    onCursorRectangleChanged: flick.ensureVisible(cursorRectangle)
                    onCursorPositionChanged: root.changed()
                    onActiveFocusChanged: root.changed()
                    onTextChanged: {
                        editorState.textLength = root.content().length
                        root.changed()
                    }
                }
            }

            Label {
                x: Theme.paddingMedium
                y: Theme.paddingMedium
                text: root.placeholderText
                font: editor.font
                color: Theme.secondaryColor
                visible: editor.length === 0 && !editor.activeFocus
            }

            MouseArea {
                anchors.fill: parent
                z: -1
                onClicked: editor.forceActiveFocus()
            }
        }

        // Send, or the microphone while the box is empty
        IconButton {
            id: sendButton

            readonly property bool mic: !root.hasText && !root.hasAttachment && root.canRecord

            anchors.right: parent.right
            anchors.rightMargin: Theme.horizontalPageMargin - Theme.paddingMedium
            anchors.verticalCenter: box.verticalCenter
            enabled: mic || root.sendable
            icon.source: mic ? "image://theme/icon-m-mic" : "image://theme/icon-m-enter-accept"
            onClicked: {
                if (mic)
                    root.micRequested()
                else
                    root.send()
            }
        }
    }

    Label {
        visible: root.label !== ""
        x: Theme.horizontalPageMargin
        width: parent.width - 2 * x
        wrapMode: Text.Wrap
        text: root.label
        font.pixelSize: Theme.fontSizeExtraSmall
        color: Theme.errorColor
    }
}
