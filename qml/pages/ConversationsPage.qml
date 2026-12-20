// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// The user's Talk conversations (mockup A). Version 0.1 has no account yet:
// logging in comes in 0.2, the conversations in 0.3.
Page {
    id: page

    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height

        PullDownMenu {
            MenuItem {
                //: Pulley menu of the conversations page
                text: qsTr("About FjordMeet")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }
        }

        Column {
            id: column
            width: parent.width

            PageHeader {
                //: The page with the user's Talk conversations
                title: qsTr("Conversations")
            }
        }

        ViewPlaceholder {
            enabled: true
            //: The app has no Nextcloud account yet
            text: qsTr("Not connected")
            //: Version 0.1 cannot log in yet
            hintText: qsTr("Logging in to your Nextcloud server comes in the next version")
        }

        VerticalScrollDecorator {}
    }
}
