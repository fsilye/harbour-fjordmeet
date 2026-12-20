// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// Unread conversations and a call in progress come here in 0.8 (mockup H)
CoverBackground {
    Image {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -Theme.paddingLarge
        source: "/usr/share/icons/hicolor/172x172/apps/harbour-fjordmeet.png"
        width: parent.width * 0.5
        height: width
        sourceSize.width: width
        sourceSize.height: height
        opacity: 0.8
    }

    Label {
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Theme.paddingLarge * 2
        }
        text: "FjordMeet"
        color: Theme.highlightColor
    }
}
