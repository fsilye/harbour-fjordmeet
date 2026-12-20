// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
// First written by the same author for FjordTalk; licensed for FjordMeet
// under GPL-3.0-or-later by its copyright holder.
// Changed for FjordMeet: theme icons instead of FjordTalk's line icons,
// and an emoji (0.12.1).

/*!
    FormatButton - a square toolbar button of the rich text editor, showing
    a letter ("B", "I", "H2") or a theme icon. When "checked" (the format is
    on at the cursor) it has a highlight background.

    Properties:
        text (string)     - the letter(s); used when iconSource is empty.
        iconSource (url)  - a theme icon ("image://theme/icon-m-link").
        emoji (string)    - an emoji, as a Twemoji picture (EmojiCell).
        checked (bool)    - the format is on.
        bold, italic (bool) - style of the letter.

    Signals: clicked() (from BackgroundItem).
*/
import QtQuick 2.0
import Sailfish.Silica 1.0

BackgroundItem {
    id: root

    property string text
    property string iconSource
    property string emoji
    property bool checked
    property bool bold
    property bool italic

    width: Theme.itemSizeSmall
    height: width

    Rectangle {
        anchors.fill: parent
        anchors.margins: Theme.paddingSmall
        radius: Theme.paddingSmall
        color: Theme.rgba(Theme.highlightBackgroundColor, 0.35)
        visible: root.checked
    }

    Label {
        anchors.centerIn: parent
        text: root.text
        font.pixelSize: Theme.fontSizeMedium
        font.bold: root.bold
        font.italic: root.italic
        color: root.highlighted || root.checked ? Theme.highlightColor : Theme.primaryColor
        visible: root.iconSource === "" && root.emoji === ""
    }

    EmojiCell {
        anchors.centerIn: parent
        size: Theme.iconSizeSmallPlus
        glyph: root.emoji
        visible: root.emoji !== ""
    }

    Image {
        anchors.centerIn: parent
        width: Theme.iconSizeSmallPlus
        height: width
        sourceSize.width: width
        sourceSize.height: height
        source: root.iconSource === "" ? ""
              : root.iconSource + "?" + (root.highlighted || root.checked ? Theme.highlightColor : Theme.primaryColor)
        visible: root.iconSource !== ""
    }
}
