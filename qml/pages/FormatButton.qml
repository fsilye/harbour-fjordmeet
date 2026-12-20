// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
// First written by the same author for FjordTalk; licensed for FjordMeet
// under GPL-3.0-or-later by its copyright holder.
// Changed for FjordMeet: theme icons instead of FjordTalk's line icons,
// and a smiley for the emoji button (0.12.1, one colour since 0.12.2).

/*!
    FormatButton - a square toolbar button of the rich text editor, showing
    a letter ("B", "I", "H2") or a theme icon. When "checked" (the format is
    on at the cursor) it has a highlight background.

    Properties:
        text (string)     - the letter(s); used when iconSource is empty.
        iconSource (url)  - a theme icon ("image://theme/icon-m-link").
        smiley (bool)     - a smiley drawn in the theme colour (emoji button).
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
    property bool smiley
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
        visible: root.iconSource === "" && !root.smiley
    }

    // A line drawing in one colour, like the theme icons
    Canvas {
        id: smileyCanvas

        readonly property color color: root.highlighted || root.checked ? Theme.highlightColor : Theme.primaryColor

        anchors.centerIn: parent
        width: Theme.iconSizeSmallPlus
        height: width
        visible: root.smiley
        onColorChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d")
            var w = width
            var line = Math.max(2, Math.round(w / 14))
            ctx.reset()
            ctx.strokeStyle = color
            ctx.fillStyle = color
            ctx.lineWidth = line
            ctx.lineCap = "round"
            ctx.beginPath()
            ctx.arc(w / 2, w / 2, w / 2 - line, 0, 2 * Math.PI)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(w * 0.36, w * 0.4, line * 0.9, 0, 2 * Math.PI)
            ctx.fill()
            ctx.beginPath()
            ctx.arc(w * 0.64, w * 0.4, line * 0.9, 0, 2 * Math.PI)
            ctx.fill()
            ctx.beginPath()
            ctx.arc(w / 2, w / 2, w * 0.25, 0.15 * Math.PI, 0.85 * Math.PI)
            ctx.stroke()
        }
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
