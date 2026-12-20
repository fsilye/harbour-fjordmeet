// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// A conversation's chat (mockup B). Reading the chat comes in 0.4.
Page {
    id: page

    property string token
    property string displayName

    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent

        PageHeader {
            id: header
            title: page.displayName
        }

        ViewPlaceholder {
            enabled: true
            //: Version 0.3 shows the conversations; reading the chat comes in 0.4
            text: qsTr("The chat comes in the next version")
        }
    }
}
