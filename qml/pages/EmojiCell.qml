// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
// First written by the same author for Tooter and PixelFish (GPL-3.0-or-later).

import QtQuick 2.0
import Sailfish.Silica 1.0
import "../js/twemoji.js" as Twemoji

// One emoji: the Twemoji picture when emoji are on (0.12.1), else the
// system font
Item {
    id: cell

    property string glyph
    property real size: Theme.iconSizeMedium

    width: size
    height: size

    Image {
        id: picture
        visible: status === Image.Ready
        source: twemoji.installed ? Twemoji.url(cell.glyph, twemoji) : ""
        anchors.fill: parent
        sourceSize.width: width
        sourceSize.height: height
        asynchronous: true
    }

    Label {
        visible: !picture.visible
        text: cell.glyph
        font.pixelSize: cell.size * 0.8
        anchors.centerIn: parent
    }
}
